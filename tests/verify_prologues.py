"""Verify all mhw_ally 15.23 hook prologues, pairings, call targets, data RVAs & E8 return-RVA tables."""
import os
import re
import sqlite3
import struct
import sys

try:
    from capstone import (
        CS_ARCH_X86,
        CS_GRP_BRANCH_RELATIVE,
        CS_GRP_CALL,
        CS_GRP_INT,
        CS_GRP_IRET,
        CS_GRP_JUMP,
        CS_GRP_RET,
        CS_MODE_64,
        Cs,
    )
    from capstone.x86 import X86_OP_MEM, X86_REG_RIP

    HAS_CAPSTONE = True
except ImportError:
    HAS_CAPSTONE = False

TEXT_VA = 0x140001000
IMAGE_BASE = 0x140000000
IMAGE_RVA_MAX = 0x06000000  # MHW:I 15.23 PE image RVA upper bound
MAX_ORIG_BYTES = 24         # InlineHook::orig[24] in src/hook_engine.h

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
DEFAULT_BIN = os.environ.get(
    "MHW_TEXT_BIN",
    os.path.normpath(
        os.path.join(SCRIPT_DIR, "..", "..", "..", "mhw_semantic", "index_final", "text_1523.bin")
    ),
)
GAME_EXE = os.environ.get(
    "MHW_GAME_EXE",
    os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"),
                 "Steam", "steamapps", "common", "Monster Hunter World", "MonsterHunterWorld.exe"),
)
SRC_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "src"))
ENGINE_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "include", "mhw_ally", "engine"))
HOOKS_DIR = os.path.join(SRC_DIR, "hooks")

# (display_name, rva, expected_bytes, hook_kind)
# Hook entry points and patched CALL sites.
NATIVE_INPUT_ENTRIES = [
    ("Global::FUN_1413128e0", 0x13128E0, bytes.fromhex("48 89 7C 24 10 48 8D B9 08 02 00 00 45 33 C9"), "Trampoline"),
    ("Global::FUN_141312960", 0x1312960, bytes.fromhex("C7 41 08 CD CC 4C 3E C7 41 0C 01 00 00 00"), "Trampoline"),
    ("Global::FUN_141312990", 0x1312990, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Global::FUN_1418d7720", 0x18D7720, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 8B 82 60 01 00 00"), "Trampoline"),
    ("Global::FUN_1418d7b60", 0x18D7B60, bytes.fromhex("48 89 7C 24 08 45 33 DB 4C 8D 41 38 4D 8D 90 80 00 00 00"), "Trampoline"),
    ("Global::FUN_1418d7c40", 0x18D7C40, bytes.fromhex("0F 10 42 08 0F 11 41 08 8B 42 18 89 41 18"), "Trampoline"),
    ("sMhPad::ctor", 0x1B157E0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Global::FUN_141b15a80", 0x1B15A80, bytes.fromhex("81 FA 00 40 00 00 0F 87 C6 00 00 00 0F 84 BA 00 00 00"), "DirectReplace"),
    ("Global::FUN_141b15c90", 0x1B15C90, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("Global::FUN_141b15da0", 0x1B15DA0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("Global::FUN_141b15e70", 0x1B15E70, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("Global::FUN_141b15f40", 0x1B15F40, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("Global::FUN_141b15fd0", 0x1B15FD0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("Global::FUN_141b160e0", 0x1B160E0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("Global::FUN_141b161b0", 0x1B161B0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("Global::FUN_141b16280", 0x1B16280, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("Global::FUN_141b16310", 0x1B16310, bytes.fromhex("40 53 48 83 EC 20 41 8B C1 4C 69 D0 D0 08 00 00"), "Trampoline"),
    ("Global::FUN_141b16380", 0x1B16380, bytes.fromhex("41 8B C1 4C 69 D0 D0 08 00 00 8B C2 4C 03 D1"), "Trampoline"),
    ("Global::FUN_141b163b0", 0x1B163B0, bytes.fromhex("40 53 48 83 EC 20 41 8B C1 4C 69 D0 D0 08 00 00"), "Trampoline"),
    ("Global::FUN_141b16420", 0x1B16420, bytes.fromhex("40 53 48 83 EC 20 41 8B C1 41 8B D8 4C 69 D0 D0 08 00 00"), "Trampoline"),
    ("Global::FUN_141b16490", 0x1B16490, bytes.fromhex("41 8B C1 4C 69 D0 D0 08 00 00 8B C2 4C 03 D1"), "Trampoline"),
    ("Global::FUN_141b164c0", 0x1B164C0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Global::FUN_141b16580", 0x1B16580, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Global::FUN_141b16640", 0x1B16640, bytes.fromhex("41 8B C0 4C 8B C9 4C 69 C0 D0 08 00 00 85 D2"), "Trampoline"),
    ("Global::FUN_141b166a0", 0x1B166A0, bytes.fromhex("44 8B D2 4C 8B C1 85 D2 75 5E 8B 81 AC 0B 00 00"), "DirectReplace"),
    ("Global::FUN_141b167a0", 0x1B167A0, bytes.fromhex("41 8B C0 4C 8B C9 4C 69 C0 D0 08 00 00 85 D2"), "Trampoline"),
    ("Global::FUN_141b16800", 0x1B16800, bytes.fromhex("41 8B C0 4C 8B C9 4C 69 C0 D0 08 00 00 85 D2"), "Trampoline"),
    ("Global::FUN_141b16860", 0x1B16860, bytes.fromhex("41 8B C0 4C 8B C9 4C 69 C0 D0 08 00 00 85 D2"), "Trampoline"),
    ("Global::FUN_141b16b80", 0x1B16B80, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Global::FUN_141b16f60", 0x1B16F60, bytes.fromhex("8B C2 48 81 C1 F0 11 00 00 48 69 D0 D0 08 00 00"), "Trampoline"),
    ("Global::FUN_141b16f80", 0x1B16F80, bytes.fromhex("44 8B CA 41 8B C0 48 69 D0 D0 08 00 00 48 03 D1"), "Trampoline"),
    ("Global::FUN_141b16fe0", 0x1B16FE0, bytes.fromhex("8B C2 48 69 D0 D0 08 00 00 8B 84 0A 58 0E 00 00"), "Trampoline"),
    ("Global::FUN_141b17010", 0x1B17010, bytes.fromhex("48 8B 05 39 C9 4F 03 0F B6 90 19 01 00 00"), "DirectReplace"),
    ("Global::FUN_141b17050", 0x1B17050, bytes.fromhex("8B 44 24 28 4C 69 C0 1A 01 00 00 8B C2 4C 03 C0"), "Trampoline"),
    ("Global::FUN_141b17080", 0x1B17080, bytes.fromhex("40 53 48 83 EC 20 F6 82 30 02 00 00 01 48 8D 9A B8 00 00 00"), "Trampoline"),
    ("Global::FUN_141b172f0", 0x1B172F0, bytes.fromhex("48 89 6C 24 18 48 89 74 24 20 57 48 83 EC 20"), "Trampoline"),
    ("sMhKeyboard::handleInput", 0x04848A0, bytes.fromhex("40 53 48 83 EC 40 48 89 7C 24 60 48 8B D9"), "Trampoline"),
    ("Global::FUN_140485470", 0x0485470, bytes.fromhex("48 89 54 24 10 53 57 41 55 41 56 48 83 EC 58"), "Trampoline"),
    ("Global::FUN_1404858b0", 0x04858B0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("Global::FUN_140485a20", 0x0485A20, bytes.fromhex("48 8B 05 31 EB D3 04 F6 80 68 0E 00 00 01"), "DirectReplace"),
    ("Global::FUN_140485a60", 0x0485A60, bytes.fromhex("4C 8B 05 F1 EA D3 04 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("Global::FUN_140485aa0", 0x0485AA0, bytes.fromhex("4C 8B 05 B1 EA D3 04 4C 8B C9 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("Global::FUN_140485af0", 0x0485AF0, bytes.fromhex("4C 8B 05 61 EA D3 04 4C 8B C9 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("Global::FUN_140485b40", 0x0485B40, bytes.fromhex("4C 8B 05 11 EA D3 04 4C 8B C9 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("Global::FUN_140485b90", 0x0485B90, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 32 DB 80 FA 01"), "Trampoline"),
    ("Global::FUN_140485c80", 0x0485C80, bytes.fromhex("48 8B 05 D1 E8 D3 04 F6 80 68 0E 00 00 01"), "DirectReplace"),
    ("Global::FUN_140485cc0", 0x0485CC0, bytes.fromhex("48 89 5C 24 08 44 8B DA 48 8B D9 48 8B 15 86 E8 D3 04"), "DirectReplace"),
    ("Global::FUN_140485d40", 0x0485D40, bytes.fromhex("4C 8B 05 11 E8 D3 04 4C 8B C9 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("sMhKeyboard::move", 0x0485D90, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("Global::FUN_1404888f0", 0x04888F0, bytes.fromhex("48 8B 15 61 BC D3 04 F6 82 68 0E 00 00 01"), "DirectReplace"),
    ("Global::FUN_140488e80", 0x0488E80, bytes.fromhex("48 89 5C 24 20 57 48 83 EC 20 8B DA 48 8B F9"), "Trampoline"),
    ("Global::FUN_140489030", 0x0489030, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 30 0F 29 74 24 20"), "Trampoline"),
    ("Global::FUN_140489080", 0x0489080, bytes.fromhex("4C 8B 05 D1 B4 D3 04 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("Global::FUN_1404890b0", 0x04890B0, bytes.fromhex("48 83 EC 08 4C 8B C9 48 8B 0D 9A B4 D3 04"), "DirectReplace"),
    ("Global::FUN_1404891a0", 0x04891A0, bytes.fromhex("4C 8B 05 B1 B3 D3 04 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("Global::FUN_1404891d0", 0x04891D0, bytes.fromhex("48 89 5C 24 08 4C 8B C9 48 8B 0D 79 B3 D3 04"), "DirectReplace"),
    ("Global::FUN_140489270", 0x0489270, bytes.fromhex("4C 8B 05 E1 B2 D3 04 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("Global::FUN_1404892a0", 0x04892A0, bytes.fromhex("48 89 5C 24 08 4C 8B C9 48 8B 0D A9 B2 D3 04"), "DirectReplace"),
    ("Global::FUN_140489340", 0x0489340, bytes.fromhex("48 89 5C 24 20 57 48 83 EC 20 48 8B 05 07 B2 D3 04"), "DirectReplace"),
    ("Global::FUN_140489490", 0x0489490, bytes.fromhex("44 8B C2 41 83 E8 05 74 4B 41 83 F8 01 74 16"), "DirectReplace"),
    ("Global::FUN_140489520", 0x0489520, bytes.fromhex("4C 8B 05 31 B0 D3 04 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("Global::FUN_140489550", 0x0489550, bytes.fromhex("48 83 EC 08 4C 8B 05 FD AF D3 04 4C 8B C9"), "DirectReplace"),
    ("Global::FUN_140489670", 0x0489670, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
]

PROLOGUES = [
    ("Bow Weapon Init", 0x2143E90, bytes.fromhex("40 53 57 41 56 48 83 EC 20 4C 8B F1 E8 6F 24 FD FF"), "Trampoline"),
    ("Bowgun Weapon Init", 0x214D270, bytes.fromhex("48 8B C4 53 48 83 EC 60 48 89 70 18 48 8B D9"), "Trampoline"),
    ("Hunting Horn Late Move", 0x2128790, bytes.fromhex("40 56 48 83 EC 20 80 B9 6B 26 00 00 00 48 8B F1"), "Trampoline"),
    ("Gunlance Shell Phase Two", 0x20EBDB0, bytes.fromhex("40 57 41 54 48 81 EC 98 01 00 00 48 8B F9"), "Trampoline"),
    ("Gunner Shell Phase Two", 0x20F1150, bytes.fromhex("40 57 48 81 EC 40 01 00 00 48 8B F9 0F 29 B4 24 30 01 00 00"), "Trampoline"),
    ("Wyvernblast Shot Hit", 0x20F8040, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Kinsect Marking Hit", 0x2104460, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 81 EC 00 01 00 00"), "Trampoline"),
    ("Capture Net Hit", 0x20E0CB0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 81 EC 00 01 00 00"), "Trampoline"),
    ("Arrow Create Hit Shell", 0x20E59A0, bytes.fromhex("48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20"), "Trampoline"),
    ("Slinger Create Hit Shell", 0x20FE420, bytes.fromhex("48 89 5C 24 10 48 89 6C 24 18 48 89 7C 24 20"), "Trampoline"),
    ("Slinger Check Hit", 0x20FE700, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Long Sword Counter Shell Message", 0x21038B0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B FA 48 8B D9"), "Trampoline"),
    ("Scheduler Player Addon Apply", 0x20745A0, bytes.fromhex("48 89 5C 24 20 57 48 83 EC 40 48 8B 99 38 01 00 00"), "Trampoline"),
    ("Gunlance Shot Message", 0x20EC5D0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 44 8B 81 1C 34 00 00"), "Trampoline"),
    ("Gunlance Stake Spawn", 0x20EB430, bytes.fromhex("40 53 48 81 EC A0 00 00 00 83 B9 1C 34 00 00 20"), "Trampoline"),
    ("Float Shell Slot First", 0x21040C2, bytes.fromhex("E8 69 4B F3 FF"), "RelativeCall"),
    ("Float Shell Slot Second", 0x21040D7, bytes.fromhex("E8 54 4B F3 FF"), "RelativeCall"),
    ("uPlayer::startGradualHeal", 0x1F58170, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 40 0F 29 74 24 30"), "Trampoline"),
    ("uPlayer::cancelGradualHeal", 0x1F60560, bytes.fromhex("85 D2 0F 88 87 00 00 00 48 89 5C 24 10 56"), "Trampoline"),
    ("uWp05::dequeueSongs", 0x2128DC0, bytes.fromhex("48 89 7C 24 10 48 8D B9 D8 24 00 00 0F B6 07"), "Trampoline"),
    ("uWp05::recitalSelfVfx", 0x2128830, bytes.fromhex("E8 6B A5 A1 FF"), "RelativeCall"),
    ("Npc service unlock save", 0x1FEAC76, bytes.fromhex("E8 35 2F BA FF"), "RelativeCall"),
    ("Ticket create info extras", 0x1B48675, bytes.fromhex("E8 66 FB E5 FF"), "RelativeCall"),
    ("Pouch camp HUD refresh", 0x18955B5, bytes.fromhex("E8 C6 A9 24 00"), "RelativeCall"),
    ("sChat::wishlistProgress", 0x1A55E20, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("save::setProgressBit", 0x135E3F0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Native pickup quest credit", 0x1898E27, bytes.fromhex("E8 F4 B1 2D 00"), "RelativeCall"),
    ("Native pickup full-pouch swap modal", 0x1898F2E, bytes.fromhex("E8 6D BD FF FF"), "RelativeCall"),
    ("BountyManager::advanceBounties", 0x0F160A0, bytes.fromhex("48 89 5C 24 18 48 89 6C 24 20 48 89 4C 24 08"), "Trampoline"),
    ("Guiding Lands final-carve lure grant", 0x0AFE965, bytes.fromhex("E8 A6 B7 84 00"), "RelativeCall"),
    ("Scope Mouse Wheel Scale", 0x2147619, bytes.fromhex("E8 72 12 34 FE"), "RelativeCall"),
    ("Scope Mouse Wheel Read", 0x2147597, bytes.fromhex("E8 F4 12 34 FE"), "RelativeCall"),
    ("Timeline Companion Flag", 0x125A419, bytes.fromhex("E8 22 A1 8D 00"), "RelativeCall"),
    ("Wide Range Item Stat", 0x11B3899, bytes.fromhex("E8 22 A0 99 00"), "RelativeCall"),
    ("Wide Range Item Result", 0x11B3876, bytes.fromhex("E8 05 20 8A 00"), "RelativeCall"),
    ("Wide Range Item Prompt", 0x11B37F9, bytes.fromhex("E8 52 EC 89 00"), "RelativeCall"),
    ("Kinsect Dust Message", 0x20F32B0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Gunlance Shell Message", 0x20ED6B0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Slinger Message", 0x20FE930, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 8B F9"), "Trampoline"),
    ("Arrow Message", 0x20E5FA0, bytes.fromhex("40 53 41 56 48 83 EC 48 48 8B 02 48 8B D9"), "Trampoline"),
    ("Bowgun Message", 0x214EB80, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 8B F9"), "Trampoline"),
    ("uWp10 message", 0x2137440, bytes.fromhex("48 89 5C 24 08 57 48 81 EC 00 01 00 00 48 8B FA"), "Trampoline"),
    ("uWp09 message", 0x2134C00, bytes.fromhex("48 89 5C 24 18 57 48 83 EC 20 48 8B FA 48 8B D9"), "Trampoline"),
    ("uWp08 message", 0x21325C0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 8B F9"), "Trampoline"),
    ("uWp06 message", 0x212B780, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B 02 48 8B D9"), "Trampoline"),
    ("Shared Weapon Message", 0x210FD60, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 40 48 8B 02 48 8B D9"), "Trampoline"),
    ("uWp04 message", 0x2127100, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B 02 48 8B D9"), "Trampoline"),
    ("uWp03 message", 0x2124B20, bytes.fromhex("40 53 41 56 48 83 EC 38 48 8B 02 48 8B D9"), "Trampoline"),
    ("uWp02 message", 0x2120A70, bytes.fromhex("48 89 5C 24 18 56 48 83 EC 40 48 8B 02 48 8B D9"), "Trampoline"),
    ("uWp01 message", 0x211E8A0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 8B F9"), "Trampoline"),
    ("uWp00 message", 0x211CBF0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 8B F9"), "Trampoline"),
    ("Secondary Parts Scene", 0x204D4A0, bytes.fromhex("40 57 48 83 EC 20 48 8B 81 B0 09 00 00 48 8B F9"), "Trampoline"),
    ("Player Parts Scene", 0x203C780, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Weapon Motion Actor", 0x210F134, bytes.fromhex("E8 D7 2E A3 FF"), "RelativeCall"),
    ("Weapon Motion Owner", 0x210F120, bytes.fromhex("E8 7B 3C A3 FF"), "RelativeCall"),
    ("Float Shell Timer Controller", 0x2103F23, bytes.fromhex("E8 E8 16 8A FF"), "RelativeCall"),
    ("Monster Hit Transport", 0x04D34CA, bytes.fromhex("E8 81 5F 7F 01"), "RelativeCall"),
    ("Monster Hit Counter Authority", 0x04C6081, bytes.fromhex("E8 1A CD 67 01"), "RelativeCall"),
    ("Gimmick Collision Receiver", 0x1CFC95D, bytes.fromhex("E8 AE 56 E4 FF"), "RelativeCall"),
    ("Weapon Init Owner", 0x211636C, bytes.fromhex("E8 2F CA A2 FF"), "RelativeCall"),
    ("Gui Transition Open", 0x1AD9DC9, bytes.fromhex("E8 22 DF 4D 00"), "RelativeCall"),
    ("Gui Transition Queue Alternate", 0x1786DBF, bytes.fromhex("E8 CC 82 FF FF"), "RelativeCall"),
    ("Gui Transition Queue Default", 0x1786DB8, bytes.fromhex("E8 23 81 FF FF"), "RelativeCall"),
    ("Transition Action", 0x1786A80, bytes.fromhex("40 53 48 83 EC 70 48 8B D9 48 89 7C 24 68"), "Trampoline"),
    ("Gui Transition Copy", 0x0259080, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18"), "Trampoline"),
    ("Wide Range Item Actor", 0x11B378D, bytes.fromhex("E8 0E F6 98 00"), "RelativeCall"),
    ("Timeline Stage Transaction", 0x1259F11, bytes.fromhex("E8 8A 8E 8E 00"), "RelativeCall"),
    ("Timeline Companion Event", 0x125A36F, bytes.fromhex("E8 2C 8A 8E 00"), "RelativeCall"),
    ("Timeline Companion Flags", 0x125A3B0, bytes.fromhex("E8 EB 89 8E 00"), "RelativeCall"),
    ("Siege Area Release", 0x172E645, bytes.fromhex("E8 56 47 41 00"), "RelativeCall"),
    ("Siege Area Enter", 0x172E711, bytes.fromhex("E8 8A 46 41 00"), "RelativeCall"),
    ("Stage Actor Update", 0x1746774, bytes.fromhex("E8 27 C6 3F 00"), "RelativeCall"),
    ("Local Action State", 0x17489A3, bytes.fromhex("E8 F8 A3 3F 00"), "RelativeCall"),
    ("Siege Area Read", 0x174B38B, bytes.fromhex("E8 10 7A 3F 00"), "RelativeCall"),
    ("Actor Cleanup", 0x17542D8, bytes.fromhex("E8 C3 EA 3E 00"), "RelativeCall"),
    ("Companion Dismiss", 0x1766252, bytes.fromhex("E8 49 CB 3D 00"), "RelativeCall"),
    ("Actor Geometry", 0x1769FCA, bytes.fromhex("E8 D1 8D 3D 00"), "RelativeCall"),
    ("Stage Area Release", 0x17742C4, bytes.fromhex("E8 D7 EA 3C 00"), "RelativeCall"),
    ("Music Stop View", 0x177493B, bytes.fromhex("E8 60 E4 3C 00"), "RelativeCall"),
    ("Music Fourth View", 0x1774959, bytes.fromhex("E8 42 E4 3C 00"), "RelativeCall"),
    ("Music Third View", 0x17749A2, bytes.fromhex("E8 F9 E3 3C 00"), "RelativeCall"),
    ("Music Second View", 0x17749E8, bytes.fromhex("E8 B3 E3 3C 00"), "RelativeCall"),
    ("Music First View", 0x1774A1F, bytes.fromhex("E8 7C E3 3C 00"), "RelativeCall"),
    ("Stage Item Action", 0x1774AA8, bytes.fromhex("E8 F3 E2 3C 00"), "RelativeCall"),
    ("Companion Progress", 0x177707E, bytes.fromhex("E8 1D BD 3C 00"), "RelativeCall"),
    ("Transition Queue Actor", 0x1786D7F, bytes.fromhex("E8 1C C0 3B 00"), "RelativeCall"),
    ("Stage Quest Flag", 0x179284B, bytes.fromhex("E8 50 05 3B 00"), "RelativeCall"),
    ("Companion Exit", 0x17985FE, bytes.fromhex("E8 9D A7 3A 00"), "RelativeCall"),
    ("Player Collision Init Actor", 0x2038029, bytes.fromhex("E8 72 AD B0 FF"), "RelativeCall"),
    ("Player Part Init Actor", 0x203814C, bytes.fromhex("E8 4F AC B0 FF"), "RelativeCall"),
    ("Player Expiry Actor", 0x2039FB0, bytes.fromhex("E8 EB 8D B0 FF"), "RelativeCall"),
    ("Player Suppress Actor", 0x203A774, bytes.fromhex("E8 27 86 B0 FF"), "RelativeCall"),
    ("Player Stage State Actor", 0x2045EBE, bytes.fromhex("E8 DD CE AF FF"), "RelativeCall"),
    ("Hit Effect View", 0x02BD9E4, bytes.fromhex("E8 B7 53 88 01"), "RelativeCall"),
    ("Claw Scene View", 0x0AD9BF3, bytes.fromhex("E8 A8 91 06 01"), "RelativeCall"),
    ("Controller Value View", 0x12FDEC8, bytes.fromhex("E8 D3 4E 84 00"), "RelativeCall"),
    ("Death Update Input", 0x1750DDC, bytes.fromhex("E8 BF 1F 3F 00"), "RelativeCall"),
    ("Death Update Fade", 0x1750E03, bytes.fromhex("E8 98 1F 3F 00"), "RelativeCall"),
    ("Death End Input", 0x175151C, bytes.fromhex("E8 7F 18 3F 00"), "RelativeCall"),
    ("Death End Fade", 0x17515A4, bytes.fromhex("E8 F7 17 3F 00"), "RelativeCall"),
    ("Health Notification View", 0x1F79DC3, bytes.fromhex("E8 D8 8F BC FF"), "RelativeCall"),
    ("Player Unit Scene View", 0x203C7A1, bytes.fromhex("E8 FA 65 B0 FF"), "RelativeCall"),
    ("Player Secondary Scene View", 0x204D4EB, bytes.fromhex("E8 B0 58 AF FF"), "RelativeCall"),
    ("Shell Hit View", 0x2080A91, bytes.fromhex("E8 0A 23 AC FF"), "RelativeCall"),
    ("Weapon Scene View", 0x210E91E, bytes.fromhex("E8 7D 44 A3 FF"), "RelativeCall"),
    ("Weapon Child Scene View", 0x211FEE6, bytes.fromhex("E8 B5 2E A2 FF"), "RelativeCall"),
    ("Kinsect Scene View", 0x213CAF2, bytes.fromhex("E8 A9 62 A0 FF"), "RelativeCall"),
    ("Effect View Actor", 0x02C30DD, bytes.fromhex("E8 2E EF 87 01"), "RelativeCall"),
    ("Camera Effect View Actor", 0x1216594, bytes.fromhex("E8 77 BA 92 00"), "RelativeCall"),
    ("Effect Hit Actor", 0x02BD642, bytes.fromhex("E8 59 57 88 01"), "RelativeCall"),
    ("Lighting Effect Controller", 0x0B42346, bytes.fromhex("E8 C5 32 E6 00"), "RelativeCall"),
    ("Lighting Reset Controller", 0x0B4272D, bytes.fromhex("E8 DE 2E E6 00"), "RelativeCall"),
    ("Music Action Lighting Controller", 0x1774B0B, bytes.fromhex("E8 00 0B 23 00"), "RelativeCall"),
    ("Respawn Lighting Controller", 0x2035611, bytes.fromhex("E8 FA FF 96 FF"), "RelativeCall"),
    ("Player Init Lighting Controller", 0x20380DE, bytes.fromhex("E8 2D D5 96 FF"), "RelativeCall"),
    ("Float Shell Recipient", 0x210411C, bytes.fromhex("E8 7F EC A3 FF"), "RelativeCall"),
    ("Float Shell Source Controller", 0x21041A5, bytes.fromhex("E8 66 14 8A FF"), "RelativeCall"),
    ("Arrow Deferred Source", 0x20E5D9A, bytes.fromhex("E8 01 D0 A5 FF"), "RelativeCall"),
    ("Slinger Deferred Source", 0x20FE83A, bytes.fromhex("E8 61 45 A4 FF"), "RelativeCall"),
    ("Quest Exit Camera Actor", 0x2042E26, bytes.fromhex("E8 75 FF AF FF"), "RelativeCall"),
    ("Quest Exit Camera Controller", 0x2042E32, bytes.fromhex("E8 D9 27 96 FF"), "RelativeCall"),
    ("Monster Search Target", 0x04A875B, bytes.fromhex("E8 B0 98 69 01"), "RelativeCall"),
    ("Reset Camera Actor", 0x1AC39C0, bytes.fromhex("E8 4B E6 07 00"), "RelativeCall"),
    ("Player Build Controller", 0x2037D81, bytes.fromhex("E8 1A B0 B0 FF"), "RelativeCall"),
    ("Player Initial Reset", 0x2038282, bytes.fromhex("E8 19 AB B0 FF"), "RelativeCall"),
    ("Player Respawn Actor", 0x20355D7, bytes.fromhex("E8 C4 D7 B0 FF"), "RelativeCall"),
    ("Controller Post Command Actor", 0x118E3BB, bytes.fromhex("E8 E0 49 9B 00"), "RelativeCall"),
    ("Player Init World Lighting", 0x20380B9, bytes.fromhex("E8 E2 AC B0 FF"), "RelativeCall"),
    ("Stage Camera World Actor", 0x128ED8C, bytes.fromhex("E8 0F 40 8B 00"), "RelativeCall"),
    ("Stage Camera World Participant", 0x11A6D1C, bytes.fromhex("E8 7F C0 99 00"), "RelativeCall"),
    ("Player Phase Two Controller", 0x2047FF4, bytes.fromhex("E8 17 D6 95 FF"), "RelativeCall"),
    ("Player Cleanup Controller", 0x2034DED, bytes.fromhex("E8 1E 08 97 FF"), "RelativeCall"),
    ("Wide Range Recipient Controller", 0x2038341, bytes.fromhex("E8 CA D2 96 FF"), "RelativeCall"),
    ("Player Death Controller", 0x2037AFF, bytes.fromhex("E8 0C DB 96 FF"), "RelativeCall"),
    ("Hud Status Controller", 0x1D9EE28, bytes.fromhex("E8 E3 67 C0 FF"), "RelativeCall"),
    ("Hud Selection Controller", 0x1E249B2, bytes.fromhex("E8 59 0C B8 FF"), "RelativeCall"),
    ("Siege Area Commit", 0x172E760, bytes.fromhex("E8 4B 7E 41 00"), "RelativeCall"),
    ("Actor Camera Geometry", 0x176A112, bytes.fromhex("E8 D9 35 83 00"), "RelativeCall"),
    ("Float Shell Grant", 0x210415D, bytes.fromhex("E8 9E 99 9E FE"), "RelativeCall"),
    ("Renderer View Controller1B19A30", 0x1B19A48, bytes.fromhex("E8 C3 BB E8 FF"), "RelativeCall"),
    ("Renderer View Controller1B19B40", 0x1B19B58, bytes.fromhex("E8 B3 BA E8 FF"), "RelativeCall"),
    ("Renderer View Controller1B19C60", 0x1B19C78, bytes.fromhex("E8 93 B9 E8 FF"), "RelativeCall"),
    ("Renderer View Controller1B19D00", 0x1B19D25, bytes.fromhex("E8 E6 B8 E8 FF"), "RelativeCall"),
    ("Renderer View Controller1B19DA0", 0x1B19DC5, bytes.fromhex("E8 46 B8 E8 FF"), "RelativeCall"),
    ("Quest Exit Receiver1", 0x1B6DE50, bytes.fromhex("E8 BB 41 FD FF"), "RelativeCall"),
    ("Quest Exit Receiver2", 0x1B70556, bytes.fromhex("E8 B5 1A FD FF"), "RelativeCall"),
    ("Quest Exit Receiver3", 0x1B70A44, bytes.fromhex("E8 C7 15 FD FF"), "RelativeCall"),
    ("Quest Exit Receiver4", 0x1B718C4, bytes.fromhex("E8 47 07 FD FF"), "RelativeCall"),
    ("Quest Exit Receiver5", 0x1B61187, bytes.fromhex("E8 84 0E FE FF"), "RelativeCall"),
    ("Human Unit Phase Two", 0x1FBD010, bytes.fromhex("40 53 48 83 EC 20 80 B9 59 05 00 00 00 48 8B D9"), "Trampoline"),
    ("Human Unit Phase Three", 0x1FBD220, bytes.fromhex("40 53 48 83 EC 20 80 B9 59 05 00 00 00 48 8B D9"), "Trampoline"),
    ("Shell Phase Two", 0x20801D0, bytes.fromhex("40 53 48 81 EC 20 01 00 00 48 8B 01 48 8B D9"), "Trampoline"),
    ("Shell Phase Three", 0x2083220, bytes.fromhex("40 53 48 83 EC 20 80 B9 79 02 00 00 00 48 8B D9"), "Trampoline"),
    ("Main Weapon Init", 0x2116310, bytes.fromhex("48 8B C4 56 57 48 81 EC 88 01 00 00 48 89 68 10"), "Trampoline"),
    ("Weapon Scene Move", 0x210E8C0, bytes.fromhex("48 8B C4 57 41 54 48 81 EC A8 00 00 00 48 89 58 08"), "Trampoline"),
    ("Heavy Bowgun Move", 0x2146720, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B D9 E8 6E 78 00 00"), "Trampoline"),
    ("Light Bowgun Move", 0x21487F0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 30 48 8B D9 E8 9E 57 00 00"), "Trampoline"),
    ("Arrow Hit Reaction", 0x20E5A80, bytes.fromhex("40 53 48 83 EC 60 83 B9 58 34 00 00 00 48 8B D9"), "Trampoline"),
    ("Slinger Hit Reaction", 0x20FE4B0, bytes.fromhex("40 53 48 83 EC 60 48 8B D9 E8 92 2C FF FF"), "Trampoline"),
    ("Float Shell Move", 0x2103EF0, bytes.fromhex("40 53 48 83 EC 20 F3 0F 10 89 20 0E 00 00"), "Trampoline"),
    ("Claw Message", 0x0ADA030, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 40 48 8B 02 48 8B F9"), "Trampoline"),
    ("Kinsect Message", 0x213FDF0, bytes.fromhex("48 89 5C 24 10 57 48 83 EC 40 48 8B 02 48 8B D9"), "Trampoline"),
    ("Monster Collision Message", 0x1C38E80, bytes.fromhex("48 89 5C 24 18 57 48 83 EC 40 48 8B DA 48 8B F9"), "Trampoline"),
    ("Gimmick Collision Message", 0x1CFC840, bytes.fromhex("48 89 5C 24 10 57 48 83 EC 30 48 8B DA 48 8B F9"), "Trampoline"),
    ("Shell Breakable Message", 0x20862B0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Wind Collision Message", 0x2097310, bytes.fromhex("48 89 5C 24 10 57 48 83 EC 40 48 8B FA 48 8B D9"), "Trampoline"),
    ("Hot Wind Collision Message", 0x2097690, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 40 48 8B DA 48 8B F9"), "Trampoline"),
    ("Hot Wind Laser Message", 0x20977A0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 40 48 8B DA 48 8B F9"), "Trampoline"),
    ("Dragon Energy Message", 0x2099560, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 40 48 8B 02 48 8B F9"), "Trampoline"),
    ("Float Shell Message", 0x2104030, bytes.fromhex("48 89 5C 24 18 57 48 83 EC 30 48 8B FA 48 8B D9"), "Trampoline"),
    ("Monster Hit Counter", 0x04C6050, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 83 B9 88 0A 02 00 02"), "Trampoline"),
    ("Monster Hit Reaction", 0x04D32E0, bytes.fromhex("48 89 5C 24 18 48 89 74 24 20 57 48 83 EC 30"), "Trampoline"),
    ("Gunlance Collision Query", 0x20EB3C0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 83 B9 1C 34 00 00 21"), "Trampoline"),
    ("Gunlance Collision Update", 0x20EFAB0, bytes.fromhex("40 53 48 83 EC 20 80 B9 02 34 00 00 00 48 8B DA"), "Trampoline"),
    ("Arrow Closure Clone", 0x20E5170, bytes.fromhex("48 8D 05 C9 51 3E 01 48 89 02 48 8B 41 08 48 89 42 08"), "Trampoline"),
    ("Slinger Closure Clone", 0x20FD810, bytes.fromhex("48 8D 05 19 19 3D 01 48 89 02 48 8B 41 08 48 89 42 08"), "Trampoline"),
    ("Shell Closure Invoke", 0x20E51B0, bytes.fromhex("4C 8B D1 45 8B 09 4D 8B 00 48 8B 12 48 8B 49 18"), "Trampoline"),
    ("Death End Action", 0x17514D0, bytes.fromhex("40 53 48 83 EC 30 48 8B D9 BA 9B 00 00 00"), "Trampoline"),
    ("Companion Dismiss Action", 0x1766200, bytes.fromhex("40 53 48 83 EC 20 48 8B D9 48 8B 49 28 E8 7E 87 4B FF"), "Trampoline"),
    ("Companion Exit Action", 0x17985C0, bytes.fromhex("40 57 48 83 EC 20 48 8B F9 BA 5D 00 00 00"), "Trampoline"),
    ("Companion Progress Action", 0x1776FB0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 50 48 8B 05 97 AF 89 03"), "Trampoline"),
    ("Siege Area Action", 0x172E680, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 50"), "Trampoline"),
    ("Stage Music Action", 0x1774900, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B 51 28"), "Trampoline"),
    ("Actor Cleanup Action", 0x1754270, bytes.fromhex("40 57 48 83 EC 20 48 8B F9 BA 9B 00 00 00"), "Trampoline"),
    ("Actor Geometry Update", 0x1769FB0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 40 48 8B DA 48 8B F9"), "Trampoline"),
    ("Death End Fade Completion", 0x175154F, bytes.fromhex("80 B8 00 02 00 00 00"), "ByteCompare"),
    ("Actor Cleanup Scene Flag", 0x1754475, bytes.fromhex("48 8B 05 EC FE A6 03"), "PointerLoad"),
    ("Scene Set Weapon Mode", 0x1B1A8F0, bytes.fromhex("48 63 81 DC EB 00 00 3B C2 74 1A 4C 8D 0D 5E 1F 8E 01"), "DirectReplace"),
    ("Scene Update Weapon Mode", 0x1B1A6D0, bytes.fromhex("8B 81 DC EB 00 00 48 8B D1 39 81 E0 EB 00 00"), "Trampoline"),
    ("Scene Copy Weapon", 0x1B1AAE0, bytes.fromhex("8B 81 CC EB 00 00 4C 8B CA 89 82 C0 02 00 00"), "Trampoline"),
    ("Scene Copy Player", 0x1B1AA70, bytes.fromhex("8B 81 C8 EB 00 00 4C 8B CA 89 82 C0 02 00 00"), "Trampoline"),
    ("Scene Copy Player Fields", 0x1B1A620, bytes.fromhex("8B 81 C8 EB 00 00 89 82 C0 02 00 00 8B 81 9C EB 00 00"), "Trampoline"),
    ("Carve actor quota check", 0x0AFE450, bytes.fromhex("40 53 48 83 EC 20 8D 42 FE 48 8B D9 83 F8 01"), "Trampoline"),
    ("Carve resource world retirement", 0x1CAE6E0, bytes.fromhex("40 53 48 83 EC 20 48 8B 42 40 48 B9 00 00 00 00 00 01 00 00"), "Trampoline"),
    ("Camp unlock world actor", 0x125A1E0, bytes.fromhex("E8 BB 8B 8E 00"), "RelativeCall"),
    ("Assist chat viewed actor", 0x11B2F5C, bytes.fromhex("E8 3F FE 98 00"), "RelativeCall"),
    ("Weapon resource viewed notifications", 0x21181C2, bytes.fromhex("E8 D9 AB A2 FF"), "RelativeCall"),
    ("Battery operator yaw", 0x102C137, bytes.fromhex("F3 0F 11 40 64"), "InstructionCall"),
    ("Battery operator pitch", 0x102C143, bytes.fromhex("F3 0F 11 48 68"), "InstructionCall"),
    ("sMhSound view-owned setter", 0x1B1B940, bytes.fromhex("89 91 30 04 00 00"), "InstructionCall"),
    ("LifeRide manager occupant assignment", 0x16B2C40, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("LifeRide manager occupancy update", 0x16B2CA0, bytes.fromhex("48 89 5C 24 18 48 89 7C 24 20 41 56 48 83 EC 30"), "Trampoline"),
    ("Timeline end actor context", 0x1259750, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B 02 48 8B F9"), "Trampoline"),
    ("Timeline start actor context", 0x1259850, bytes.fromhex("40 55 48 81 EC 20 01 00 00 48 8B EA 48 8B D1"), "Trampoline"),
    ("Timeline event actor context", 0x1259D60, bytes.fromhex("48 89 5C 24 18 57 48 83 EC 20 48 8B 02 48 8B D9"), "Trampoline"),
    ("Timeline camp selection actor", 0x125A239, bytes.fromhex("E8 62 8B 8E 00"), "RelativeCall"),
    ("Actor camp selection operand", 0x125A246, bytes.fromhex("48 8B 05 C3 3C DB 03"), "PointerLoad"),
    ("Timeline actor time continuation", 0x125A53B, bytes.fromhex("E8 60 88 8E 00"), "RelativeCall"),
    ("PopIcon viewed native update", 0x0283C50, bytes.fromhex("48 89 5C 24 20 57 48 83 EC 20 48 8B D9 48 8B 0D 3C B0 D8 04"), "Trampoline"),
    ("Capture working-save actor", 0x1754D05, bytes.fromhex("E8 46 72 A4 FF"), "RelativeCall"),
    ("Capture working-save actor (second)", 0x17550D0, bytes.fromhex("E8 7B 6E A4 FF"), "RelativeCall"),
    ("Ballista action scope", 0x172ED80, bytes.fromhex("48 83 EC 28 48 8B 51 28 48 89 5C 24 30 48 8B D9"), "Trampoline"),
    ("Ballista viewed ammo first", 0x06130A2, bytes.fromhex("48 8B 05 97 15 BB 04"), "PointerLoad"),
    ("Ballista viewed ammo second", 0x061312A, bytes.fromhex("48 8B 05 0F 15 BB 04"), "PointerLoad"),
    ("PassiveObject registration producer", 0x125AA00, bytes.fromhex("48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20"), "Trampoline"),
    ("Battery seat predicate", 0x102BFB5, bytes.fromhex("E8 E6 6D B1 00"), "RelativeCall"),
    ("Ballista action actor", 0x172EDBE, bytes.fromhex("E8 DD 3F 41 00"), "RelativeCall"),
    ("Capture view display", 0x1AE4D30, bytes.fromhex("48 89 74 24 18 55 57 41 56 48 8D AC 24 60 FF FF FF"), "Trampoline"),
    ("Capture view display reset", 0x119BFDC, bytes.fromhex("E8 EF 7B 16 FF"), "RelativeCall"),
    ("Capture net view display reset", 0x203962D, bytes.fromhex("E8 9E A5 2C FE"), "RelativeCall"),
    ("Player setup visual publication", 0x204305D, bytes.fromhex("E8 8E 68 2B FF"), "RelativeCall"),
    ("CaptureFirst native controller", 0x1754CF0, bytes.fromhex("E8 1B 09 25 00"), "RelativeCall"),
    ("CaptureSecond native controller", 0x17550B3, bytes.fromhex("E8 58 05 25 00"), "RelativeCall"),
    ("RadialItem native controller", 0x1AEA217, bytes.fromhex("E8 F4 B3 EB FF"), "RelativeCall"),
    ("EnemyScalar native controller", 0x1CB4395, bytes.fromhex("E8 76 12 CF FF"), "RelativeCall"),
    ("EnemyDistance native controller", 0x1CB9397, bytes.fromhex("E8 74 C2 CE FF"), "RelativeCall"),
    ("ItemHud native controller", 0x1E2B6B2, bytes.fromhex("E8 59 9F B7 FF"), "RelativeCall"),
    ("PlayerSetup native controller", 0x204303D, bytes.fromhex("E8 CE 25 96 FF"), "RelativeCall"),
    ("NpcMode native controller", 0x1BC2CC0, bytes.fromhex("E8 4B 29 DE FF"), "RelativeCall"),
    ("PopIcon native controller", 0x0283C7D, bytes.fromhex("E8 8E 19 72 01"), "RelativeCall"),
    ("AreaHint native controller", 0x0286294, bytes.fromhex("E8 77 F3 71 01"), "RelativeCall"),
    ("CompanionView native controller", 0x1B3CEE7, bytes.fromhex("E8 24 87 E6 FF"), "RelativeCall"),
    ("EnemyScalarView", 0x1CB4388, bytes.fromhex("E8 83 DC E8 FF"), "RelativeCall"),
    ("EnemyDistanceView", 0x1CB938A, bytes.fromhex("E8 81 8C E8 FF"), "RelativeCall"),
    ("CompanionView", 0x1B3CEDA, bytes.fromhex("E8 31 51 00 00"), "RelativeCall"),
    ("PopIconView", 0x0283C64, bytes.fromhex("E8 A7 E3 8B 01"), "RelativeCall"),
    ("AreaHintView", 0x0286289, bytes.fromhex("E8 82 BD 8B 01"), "RelativeCall"),
    ("ItemHudView", 0x1E2B6A7, bytes.fromhex("E8 64 69 D1 FF"), "RelativeCall"),
    ("ActionStartListener", 0x12190DB, bytes.fromhex("E8 C0 9C 92 00"), "RelativeCall"),
    ("ActionEndListener", 0x121EE4C, bytes.fromhex("E8 4F 3F 92 00"), "RelativeCall"),
    ("AreaBeginListener", 0x173CF14, bytes.fromhex("E8 87 5E 40 00"), "RelativeCall"),
    ("AreaEndListener", 0x173CFDA, bytes.fromhex("E8 C1 5D 40 00"), "RelativeCall"),
    ("ActionResetListener", 0x18908EB, bytes.fromhex("E8 B0 24 2B 00"), "RelativeCall"),
    ("WeaponStatusListener", 0x1F778F0, bytes.fromhex("E8 AB B4 BC FF"), "RelativeCall"),
    ("Ballista Action selected ammo", 0x172EDCB, bytes.fromhex("48 8B 05 6E 58 A9 03"), "PointerLoad"),
    ("Ballista Ready selected ammo", 0x1D247FE, bytes.fromhex("48 8B 05 3B FE 49 03"), "PointerLoad"),
    ("Ballista Shot selected ammo", 0x1D2482E, bytes.fromhex("48 8B 05 0B FE 49 03"), "PointerLoad"),
    ("Gather actor peek", 0x1CF3257, bytes.fromhex("E8 34 F3 5E FF"), "RelativeCall"),
    ("Gather actor dequeue", 0x1CF390A, bytes.fromhex("E8 D1 EC 5E FF"), "RelativeCall"),
    ("PopPickGrant working save grant", 0x18989E0, bytes.fromhex("44 89 44 24 18 48 89 4C 24 08 55 57 41 54"), "Trampoline"),
    ("Carve actor dequeue", 0x0AFE7EB, bytes.fromhex("E8 F0 3D 7E 00"), "RelativeCall"),
    ("Enemy carve holder commit", 0x1CC833D, bytes.fromhex("E8 4E 64 E3 FE"), "RelativeCall"),
    ("Detached part carve holder commit", 0x1C88BD6, bytes.fromhex("E8 B5 5B E7 FE"), "RelativeCall"),
    ("Gather world resource disable", 0x1CF3AA0, bytes.fromhex("E8 5B 03 00 00"), "RelativeCall"),
    ("Gather world resource deactivation", 0x1CF3A7D, bytes.fromhex("E8 CE 8A FF FF"), "RelativeCall"),
    ("Gather CancelRequest", 0x1CF322E, bytes.fromhex("83 A3 14 0E 00 00 EF"), "InstructionCall"),
    ("Gather CommitRequest", 0x1CF3280, bytes.fromhex("83 A3 14 0E 00 00 EF"), "InstructionCall"),
    ("Gather SetRequest", 0x1CF3265, bytes.fromhex("83 8B 14 0E 00 00 10"), "InstructionCall"),
    ("Gather StartCache", 0x1CF325F, bytes.fromhex("89 8B 04 0E 00 00"), "InstructionCall"),
    ("Gather CommitCache", 0x1CF3A2C, bytes.fromhex("44 89 AE 04 0E 00 00"), "InstructionCall"),
    ("Gather CommitItem", 0x1CF3A26, bytes.fromhex("89 8E 00 0E 00 00"), "InstructionCall"),
    ("Gather CommitFlagsRead", 0x1CF37F5, bytes.fromhex("8B 89 14 0E 00 00"), "InstructionCall"),
    ("Gather CommitFlagsReadResult", 0x1CF3A33, bytes.fromhex("8B 86 14 0E 00 00"), "InstructionCall"),
    ("Gather CommitFlagsEarly", 0x1CF3817, bytes.fromhex("89 8E 14 0E 00 00"), "InstructionCall"),
    ("Gather CommitFlagsActive", 0x1CF38E8, bytes.fromhex("89 8E 14 0E 00 00"), "InstructionCall"),
    ("Gather CommitFlagsResult", 0x1CF3A46, bytes.fromhex("89 86 14 0E 00 00"), "InstructionCall"),
    ("Gather CommitFlagsEnd", 0x1CF3D78, bytes.fromhex("81 A6 14 0E 00 00 FF FD FF FF"), "InstructionCall"),
    ("cPopPickData lifetime", 0x12E22B0, bytes.fromhex("48 8D 05 D1 7E F6 01 48 89 01 33 C0 48 89 81 C8 00 00 00"), "Trampoline"),
    ("cPopPickData native refill", 0x12E26B0, bytes.fromhex("48 89 5C 24 10 56 48 83 EC 30 48 8B F2 48 8B D9"), "Trampoline"),
    ("Native loot RNG owner", 0x189896B, bytes.fromhex("E8 C0 C4 8D 00"), "RelativeCall"),
    ("PlMaster fishing cast", 0x11B41C0, bytes.fromhex("40 53 48 83 EC 30 F3 0F 10 81 F0 0D 00 00"), "Trampoline"),
    ("PlMaster fishing release", 0x11AD9C0, bytes.fromhex("40 53 48 83 EC 20 48 8D 99 C8 0D 00 00 48 8B 13"), "Trampoline"),
    ("Fishing actor cast control", 0x1754693, bytes.fromhex("E8 88 C0 A4 FF"), "RelativeCall"),
    ("Fishing actor hook notification", 0x119C040, bytes.fromhex("E8 EB 12 8F 00"), "RelativeCall"),
    ("Fishing bite update", 0x1D34090, bytes.fromhex("40 56 48 83 EC 50 48 8B F1 48 8B 0D D0 9E 2D 03"), "Trampoline"),
    ("Fishing reel update", 0x1D34300, bytes.fromhex("40 56 48 83 EC 40 48 8B F1 48 8B 0D 60 9C 2D 03"), "Trampoline"),
    ("Fishing vibration request", 0x1A8D630, bytes.fromhex("40 53 48 83 EC 20 48 8B 0D 63 16 58 03 0F B6 DA"), "Trampoline"),
    ("Fishing controller profile", 0x1A8D670, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 40 0F 57 C0 0F 29 74 24 30"), "Trampoline"),
    ("Fishing action controller", 0x175467B, bytes.fromhex("E8 90 0F 25 00"), "RelativeCall"),
    ("Fishing timing actor", 0x1A8CBB3, bytes.fromhex("E8 58 54 0B 00"), "RelativeCall"),
    ("Fishing timing controller", 0x1A8CBC0, bytes.fromhex("E8 4B 8A F1 FF"), "RelativeCall"),
    ("Fishing pose actor", 0x1A8CE2B, bytes.fromhex("E8 E0 51 0B 00"), "RelativeCall"),
    ("Fishing pose controller", 0x1A8CE38, bytes.fromhex("E8 D3 87 F1 FF"), "RelativeCall"),
    ("Fishing recovery actor", 0x1A8D34B, bytes.fromhex("E8 C0 4C 0B 00"), "RelativeCall"),
    ("Fishing recovery controller", 0x1A8D358, bytes.fromhex("E8 B3 82 F1 FF"), "RelativeCall"),
    ("Fishing rod actor", 0x1A8D38B, bytes.fromhex("E8 80 4C 0B 00"), "RelativeCall"),
    ("Fishing rod controller", 0x1A8D398, bytes.fromhex("E8 73 82 F1 FF"), "RelativeCall"),
    ("Fishing range actor", 0x1A8D3DF, bytes.fromhex("E8 2C 4C 0B 00"), "RelativeCall"),
    ("Fishing range controller", 0x1A8D3F5, bytes.fromhex("E8 16 82 F1 FF"), "RelativeCall"),
    ("Fishing reset actor", 0x1A8D50B, bytes.fromhex("E8 00 4B 0B 00"), "RelativeCall"),
    ("Fishing reset controller", 0x1A8D518, bytes.fromhex("E8 F3 80 F1 FF"), "RelativeCall"),
    ("Fishing rumble actor", 0x1A8D640, bytes.fromhex("E8 CB 49 0B 00"), "RelativeCall"),
    ("Fishing rumble controller", 0x1A8D64D, bytes.fromhex("E8 BE 7F F1 FF"), "RelativeCall"),
    ("Fishing profile actor", 0x1A8D6A1, bytes.fromhex("E8 6A 49 0B 00"), "RelativeCall"),
    ("Fishing profile controller", 0x1A8D6AE, bytes.fromhex("E8 5D 7F F1 FF"), "RelativeCall"),
    ("Camp food sit action", 0x0EECF90, bytes.fromhex("40 53 48 83 EC 20 48 8B D9 45 33 C0 48 8B 49 28"), "Trampoline"),
    ("Camp food eat action", 0x0EED340, bytes.fromhex("40 53 48 83 EC 20 48 8B D9 48 8B 49 28 E8 DE 53 07 01"), "Trampoline"),
    ("House bed begin action", 0x0EEF570, bytes.fromhex("48 8B C4 55 56 41 57 48 8D 68 D8 48 81 EC 10 01 00 00"), "Trampoline"),
    ("House bed end action", 0x0EEF870, bytes.fromhex("40 53 48 83 EC 20 48 8B D9 45 33 C0 48 8B 49 28"), "Trampoline"),
    ("Camp food sit actor", 0x0EED02D, bytes.fromhex("E8 6E 5D C5 00"), "RelativeCall"),
    ("Camp food eat actor", 0x0EED382, bytes.fromhex("E8 19 5A C5 00"), "RelativeCall"),
    ("Camp food controller actor", 0x0EED3A2, bytes.fromhex("E8 F9 59 C5 00"), "RelativeCall"),
    ("Camp food viewed hint", 0x0EED078, bytes.fromhex("E8 83 82 BF 00"), "RelativeCall"),
    ("House bed begin actor", 0x0EEF624, bytes.fromhex("E8 77 37 C5 00"), "RelativeCall"),
    ("House bed end actor", 0x0EEF8A4, bytes.fromhex("E8 F7 34 C5 00"), "RelativeCall"),
    ("uPlayer::changeWeapon", 0x1F5A410, bytes.fromhex("48 8B C4 55 41 54 48 81 EC 38 01 00 00 48 89 70 E8"), "Trampoline"),
    ("Weapon change listener actor", 0x1F5A76B, bytes.fromhex("E8 30 86 BE FF"), "RelativeCall"),
    ("uPlayer sound equip", 0x2041700, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("Sound equip actor", 0x20417B1, bytes.fromhex("E8 EA 15 B0 FF"), "RelativeCall"),
    ("Actor sound output", 0x20417BA, bytes.fromhex("48 8B 05 7F D1 FC 02"), "PointerLoad"),
    ("Quest sound override", 0x204180A, bytes.fromhex("48 8B 05 2F D1 FC 02"), "PointerLoad"),
    ("Instancing action actor", 0x173966A, bytes.fromhex("E8 31 97 40 00"), "RelativeCall"),
    ("Act instancing view output", 0x173967A, bytes.fromhex("48 8B 05 CF BA A8 03"), "PointerLoad"),
    ("Quest-time item action", 0x175B1C0, bytes.fromhex("48 8B C4 57 48 81 EC A0 01 00 00 0F 28 05 7E 4D C0 01"), "Trampoline"),
    ("Quest-time record authority", 0x175B354, bytes.fromhex("E8 47 7A 3E 00"), "RelativeCall"),
    ("Quest-time view LED", 0x175B46E, bytes.fromhex("E8 1D D1 FD 00"), "RelativeCall"),
    ("uAnimal036 actor score", 0x1BF2C9F, bytes.fromhex("E8 6C F4 FF FF"), "RelativeCall"),
    ("Stage broadcast request", 0x12F8263, bytes.fromhex("E8 38 AB 84 00"), "RelativeCall"),
    ("sGimmick world broadcast", 0x1A9B920, bytes.fromhex("48 89 5C 24 10 56 48 83 EC 30 33 F6 48 89 7C 24 40"), "Trampoline"),
    ("uGm063 actor intro test", 0x10232A9, bytes.fromhex("38 83 10 0D 00 00"), "InstructionCall"),
    ("uGm063 actor intro commit", 0x0EF7232, bytes.fromhex("C6 83 10 0D 00 00 01"), "InstructionCall"),
    ("uGm063 intro reset", 0x10236CE, bytes.fromhex("C6 83 10 0D 00 00 00"), "InstructionCall"),
    ("PassiveObject::check", 0x13E61D0, bytes.fromhex("40 53 48 83 EC 40 80 79 78 00 48 8B D9 0F 84 C4 00 00 00"), "Trampoline"),
    ("sActBtn registry reset", 0x1A42880, bytes.fromhex("33 C0 C7 81 38 AC 03 00 00 00 80 BF 48 89 81 C0 A9 03 00"), "Trampoline"),
    ("sActBtn::register", 0x1A428D0, bytes.fromhex("48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20"), "Trampoline"),
    ("sActBtn viewed prompt", 0x1A4341A, bytes.fromhex("E8 D1 13 2A FF"), "RelativeCall"),
    ("PassiveObject local owner", 0x125AB1E, bytes.fromhex("E8 7D 82 8E 00"), "RelativeCall"),
    ("LifeRide claim packet", 0x1CC6A49, bytes.fromhex("E8 62 78 E4 FF"), "RelativeCall"),
    ("LifeRide notify packet", 0x1CC6AA5, bytes.fromhex("E8 06 78 E4 FF"), "RelativeCall"),
    ("Farcaster completion actor", 0x17A8994, bytes.fromhex("E8 07 A4 39 00"), "RelativeCall"),
    ("Shuffle bag native controller", 0x1F5A84A, bytes.fromhex("E8 C1 AD A4 FF"), "RelativeCall"),
    ("Action prompt actor controller", 0x1A43354, bytes.fromhex("E8 B7 22 F6 FF"), "RelativeCall"),
    ("uGm005 overlap actor", 0x1D050CE, bytes.fromhex("E8 CD DC E3 FF"), "RelativeCall"),
    ("uGm005 overlap hint", 0x1D0512D, bytes.fromhex("E8 CE 01 DE FF"), "RelativeCall"),
    ("uGm005::onMessage", 0x1D05000, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 8B F9"), "Trampoline"),
    ("FadeTravelWait", 0x17A6A8B, bytes.fromhex("48 8B 05 3E 74 86 03"), "PointerLoad"),
    ("FadeEventPhaseFirst", 0x2038AB0, bytes.fromhex("48 8B 05 19 54 FD 02"), "PointerLoad"),
    ("FadeEventPhaseSecond", 0x2038ADE, bytes.fromhex("48 8B 05 EB 53 FD 02"), "PointerLoad"),
    ("FadeEventPhaseThird", 0x2038B1D, bytes.fromhex("48 8B 05 AC 53 FD 02"), "PointerLoad"),
    ("FadeEventPhaseFourth", 0x2038B3F, bytes.fromhex("48 8B 05 8A 53 FD 02"), "PointerLoad"),
    ("FadeEventEnable", 0x1FB1337, bytes.fromhex("48 8B 05 92 CB 05 03"), "PointerLoad"),
    ("FadeEventDisable", 0x1FB1256, bytes.fromhex("48 8B 05 73 CC 05 03"), "PointerLoad"),
    ("event active camera", 0x1FB1C77, bytes.fromhex("48 8B 05 82 27 21 03"), "PointerLoad"),
    ("sMhCamera effective active camera", 0x1AC3CC0, bytes.fromhex("48 63 05 6D 60 A1 01 4C 8B C1 48 69 C0 A0 01 00 00"), "Trampoline"),
    ("actor action BGM", 0x1742952, bytes.fromhex("E8 49 4E 45 00"), "RelativeCall"),
    ("PlMaster::init", 0x11A11C0, bytes.fromhex("48 89 5C 24 10 48 89 6C 24 18 56 57 41 56"), "Trampoline"),
    ("PlMaster init time effects", 0x11A148A, bytes.fromhex("E8 11 09 9E 00"), "RelativeCall"),
    ("uPlayer init sound latch", 0x2037E3C, bytes.fromhex("48 8B 05 FD 6A FD 02"), "PointerLoad"),
    ("HudIconBarterTick", 0x56F830, bytes.fromhex("40 56 48 83 EC 50 F7 81 98 22 00 00 11 00 00 80"), "Trampoline"),
    ("HudPhotoInput", 0x573530, bytes.fromhex("40 53 48 83 EC 20 48 8B D9 48 8B 0D 60 B7 A9 04"), "Trampoline"),
    ("HudItemBaseTick", 0x1E27690, bytes.fromhex("40 53 48 83 EC 20 80 B9 00 29 00 00 00 48 8B D9"), "Trampoline"),
    ("HudTutorialTick", 0x1E60700, bytes.fromhex("48 8B C4 41 57 48 83 EC 70 83 B9 04 1D 00 00 00"), "Trampoline"),
    ("HudTutorialPartsTick", 0x1E61EF0, bytes.fromhex("40 53 48 83 EC 20 83 B9 04 1D 00 00 00 48 8B D9"), "Trampoline"),
    ("HudVoiceChatTick", 0x1E62730, bytes.fromhex("40 57 48 83 EC 30 8B 81 04 1D 00 00 48 8B F9"), "Trampoline"),
    ("HudRadarTick", 0x1E50270, bytes.fromhex("48 8B C4 53 48 81 EC 90 00 00 00 83 B9 04 1D 00 00 00"), "Trampoline"),
    ("HudPopIconTick", 0x1E3B1A0, bytes.fromhex("48 89 5C 24 18 48 89 6C 24 20 57 48 83 EC 30"), "Trampoline"),
    ("HudTargetCameraShow", 0x1E5DD40, bytes.fromhex("40 53 48 83 EC 20 48 8B D9 C6 81 42 30 00 00 00"), "Trampoline"),
    ("HudTargetCameraUpdate", 0x1E5DE50, bytes.fromhex("40 53 48 83 EC 30 83 B9 20 30 00 00 FF 48 8B D9"), "Trampoline"),
    ("HudTargetCameraActivate", 0x1E5EA50, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B D9 48 8B 89 F0 28 00 00"), "Trampoline"),
    ("HudTargetCameraSetup", 0x1E5EB20, bytes.fromhex("48 89 5C 24 18 48 89 6C 24 20 57 48 83 EC 20"), "Trampoline"),
    ("HudTutorialInput", 0x1E5F7C0, bytes.fromhex("48 89 5C 24 10 57 48 83 EC 20 48 8B F9 48 8B 0D CC F4 1A 03"), "Trampoline"),
    ("sMhCamera fade request", 0x1AC3A10, bytes.fromhex("40 57 48 83 EC 30 80 79 30 00 48 89 5C 24 40"), "Trampoline"),
    ("sMhCamera restore request", 0x1AC51E0, bytes.fromhex("40 57 48 83 EC 30 80 79 30 00 48 89 5C 24 40"), "Trampoline"),
    ("uPlayer::onDead", 0x2037AC0, bytes.fromhex("40 53 48 83 EC 20 48 8B D9 E8 72 78 F2 FF"), "Trampoline"),
    ("cPlCameraController lens ratio", 0x129F800, bytes.fromhex("40 53 48 83 EC 20 48 8B 81 90 1E 00 00 48 8B D9"), "Trampoline"),
    ("stage camera owner", 0x1768685, bytes.fromhex("E8 D6 A6 34 00"), "RelativeCall"),
    ("travel stage time effects", 0x17AB30B, bytes.fromhex("E8 90 6A 3D 00"), "RelativeCall"),
    ("travel render fade reset", 0x17639A2, bytes.fromhex("E8 A9 6C 3B 00"), "RelativeCall"),
    ("uPlayer source latch controller", 0x2042D4B, bytes.fromhex("E8 C0 28 96 FF"), "RelativeCall"),
    ("uMhGUI::onMessage", 0x1FB7D30, bytes.fromhex("40 53 48 83 EC 20 48 8B 02 48 8B D9 48 8B CA"), "Trampoline"),
    ("uGUIHudTutorial::onMessage", 0x1E60A90, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 8B F9"), "Trampoline"),
    ("uGUIHudTutorialParts::onMessage", 0x1E61FD0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 8B F9"), "Trampoline"),
    ("HudPhotoSetup", 0x572C40, bytes.fromhex("48 89 5C 24 18 48 89 74 24 20 55 57 41 57"), "Trampoline"),
    ("HudCustomizeSetup", 0xABD290, bytes.fromhex("48 89 5C 24 18 48 89 6C 24 20 56 57 41 57"), "Trampoline"),
    ("HudTalkChoiceSetup", 0xABE120, bytes.fromhex("40 53 48 83 EC 20 48 8B 81 A0 02 00 00 48 8B D9"), "Trampoline"),
    ("HudLoginBonusSetup", 0x10AB870, bytes.fromhex("40 53 48 83 EC 30 48 8D 15 FF 9D 16 02 48 8B D9"), "Trampoline"),
    ("HudStartMenuIconSetup", 0x10AD460, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 60 48 8D 15 37 89 16 02"), "Trampoline"),
    ("HudQuestInfoSetup", 0x1E43B70, bytes.fromhex("48 8B C4 48 89 58 08 48 89 68 10 48 89 70 18"), "Trampoline"),
    ("HudItemBaseSetup", 0x1E27140, bytes.fromhex("40 53 48 83 EC 20 48 8B D9 48 8B 0D 50 7B 1E 03"), "Trampoline"),
    ("HudQuestInfoTick", 0x1E447C0, bytes.fromhex("40 53 48 83 EC 20 48 8B D9 E8 52 1E 00 00"), "Trampoline"),
    ("HudCharacterModel", 0x1D5C8E0, bytes.fromhex("48 89 5C 24 18 57 48 83 EC 20 48 8B F9 48 8B 0D AC 23 2B 03"), "Trampoline"),
    ("HudSelectWindowTick", 0x1D8EA10, bytes.fromhex("40 53 48 83 EC 30 48 8B D9 48 89 74 24 28"), "Trampoline"),
    ("HudSelectWindowLoad", 0x1D8EFF0, bytes.fromhex("40 53 48 83 EC 20 48 83 B9 38 2C 00 00 00"), "Trampoline"),
    ("HudSelectWindowQueue", 0x1D8EE40, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("uGUIStatusSideBar::loadStartMenuStatus", 0x1EE7AB0, bytes.fromhex("48 8B C4 48 89 58 08 48 89 68 10 48 89 70 18"), "Trampoline"),
    ("uGUIStatusSideBar::refreshEquipWork", 0x1EEBB20, bytes.fromhex("48 89 5C 24 18 56 57 41 56 48 83 EC 20 48 8B F9"), "Trampoline"),
    ("sMhGUI::queuePouchCampHudRefresh", 0x1ADFF80, bytes.fromhex("48 89 5C 24 10 55 48 8D 6C 24 A9 48 81 EC E0 00 00 00"), "Trampoline"),
    ("sMhGUI::applyPouchHudRefresh", 0x1AD5040, bytes.fromhex("40 53 48 83 EC 20 48 8B 41 08 48 8B D9 48 8B 88 C0 40 01 00"), "Trampoline"),
    ("uGUIRadialShortcut::refreshItemsThunk", 0x10AB3D0, bytes.fromhex("48 81 C1 60 2A 00 00 48 8B 01 48 FF 60 08"), "DirectReplace"),
    ("sPlayer::onNetworkMemberJoin", 0x1B448C0, bytes.fromhex("40 56 41 56 41 57 48 83 EC 40 4C 8B F9 45 8B F0"), "Trampoline"),
    ("sOtomo popup companion check", 0x1B3767E, bytes.fromhex("E8 BD B7 FF FF"), "RelativeCall"),
    ("sOtomo popup companion target", 0x1B376A9, bytes.fromhex("E8 92 B7 FF FF"), "RelativeCall"),
    ("HudSelectWindowCleanup", 0x1D8DD10, bytes.fromhex("40 53 48 83 EC 20 8B 81 A0 29 00 00 48 8B D9"), "Trampoline"),
    ("HudSelectWindowCleanupFade", 0x1D8DD67, bytes.fromhex("48 8B 0D 62 01 28 03"), "PointerLoad"),
    ("HudSelectWindowStartFade", 0x1D8EBD5, bytes.fromhex("48 8B 0D F4 F2 27 03"), "PointerLoad"),
    ("HudSelectWindowEndFade", 0x1D8EC17, bytes.fromhex("48 8B 0D B2 F2 27 03"), "PointerLoad"),
    ("sMhGUI::scheduleOperation", 0x1AE7490, bytes.fromhex("40 53 48 81 EC E0 00 00 00 80 79 30 00 48 8B D9"), "Trampoline"),
    ("sMhGUI::close", 0x1AE5700, bytes.fromhex("48 89 5C 24 10 55 48 8D 6C 24 D0 48 81 EC 30 01 00 00"), "Trampoline"),
    ("uInterpolationCamera::move", 0x1F7E1F0, bytes.fromhex("4C 8B DC 53 48 81 EC C0 00 00 00 80 B9 A0 01 00 00 00"), "Trampoline"),
    ("sMhCamera owned request", 0x1AC3A90, bytes.fromhex("40 57 48 83 EC 40 80 79 30 00 48 89 5C 24 50"), "Trampoline"),
    ("PlMaster native Wide-Range delivery", 0x11A2660, bytes.fromhex("40 53 56 41 56 48 83 EC 40 8B 91 BC 4F 00 00"), "Trampoline"),
    ("Wide-Range target sink", 0x11A27B2, bytes.fromhex("E8 69 31 DD 00"), "RelativeCall"),
    ("reset camp spawn lookup", 0x20456D2, bytes.fromhex("E8 D9 C1 A7 FF"), "RelativeCall"),
    ("InterpolationInstantOutput", 0x1F7E7D0, bytes.fromhex("48 8B 05 29 5C 24 03"), "PointerLoad"),
    ("InterpolationDirectOutput", 0x1F7E81C, bytes.fromhex("48 8B 05 DD 5B 24 03"), "PointerLoad"),
    ("InterpolationStartOutput", 0x1F7E874, bytes.fromhex("48 8B 05 85 5B 24 03"), "PointerLoad"),
    ("InterpolationDirty", 0x1F7E83E, bytes.fromhex("48 8B 05 3B F9 08 03"), "PointerLoad"),
    ("InterpolationCameraMatrix", 0x1F7E061, bytes.fromhex("48 8B 0D 98 63 24 03"), "PointerLoad"),
    ("InterpolationStopOutput", 0x1F7E61D, bytes.fromhex("48 8B 05 DC 5D 24 03"), "PointerLoad"),
    ("InterpolationActiveCheck", 0x1F7E5EA, bytes.fromhex("48 8B 0D 0F 5E 24 03"), "PointerLoad"),
    ("sTime::updateEffectParameters", 0x1B82E80, bytes.fromhex("40 53 48 83 EC 40 80 79 72 00 48 8B D9 0F 84 D5 02 00 00"), "Trampoline"),
    ("PlMaster reset time effects", 0x1193ACC, bytes.fromhex("E8 CF E2 9E 00"), "RelativeCall"),
    ("TimeEffectsClearRequest", 0x12597CE, bytes.fromhex("48 8B 05 5B A0 DB 03"), "PointerLoad"),
    ("TimeEffectsStartRequest", 0x12598A1, bytes.fromhex("48 8B 05 88 9F DB 03"), "PointerLoad"),
    ("TimeEffectsStartLatch", 0x12598AC, bytes.fromhex("48 8B 05 7D 9F DB 03"), "PointerLoad"),
    ("TimeEffectsEventRequest", 0x125A50F, bytes.fromhex("48 8B 05 1A 93 DB 03"), "PointerLoad"),
    ("TimeEffectsEventLatch", 0x125A51A, bytes.fromhex("48 8B 05 0F 93 DB 03"), "PointerLoad"),
    ("cCamShakeMgr::add", 0x289D40, bytes.fromhex("4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08"), "Trampoline"),
    ("sMhCamera shake output", 0x1AC4582, bytes.fromhex("E8 19 5D 7C FE"), "RelativeCall"),
    ("sOtomo current companion", 0x1B32580, bytes.fromhex("48 8B 05 31 1D 69 03 80 B8 EA D2 00 00 01"), "DirectReplace"),
    ("phase 2 camera event companion", 0x11A9B4B, bytes.fromhex("E8 F0 FA 98 00"), "RelativeCall"),
    ("phase 2 camera event companions", 0x11A9B57, bytes.fromhex("E8 14 FC 98 00"), "RelativeCall"),
    ("FadeArrival", 0x17A641F, bytes.fromhex("48 8B 0D AA 7A 86 03"), "PointerLoad"),
    ("FadeTravelStart", 0x17A693F, bytes.fromhex("48 8B 15 8A 75 86 03"), "PointerLoad"),
    ("FadeTravelRestart", 0x17A69D8, bytes.fromhex("48 8B 0D F1 74 86 03"), "PointerLoad"),
    ("FadeFarcasterStart", 0x17A8925, bytes.fromhex("48 8B 0D A4 55 86 03"), "PointerLoad"),
    ("FadeFarcasterState", 0x17A8940, bytes.fromhex("48 8B 15 89 55 86 03"), "PointerLoad"),
    ("FadeEventStart", 0x585CB5, bytes.fromhex("48 8B 0D 14 82 A8 04"), "PointerLoad"),
    ("FadePreMove", 0x11A2CB2, bytes.fromhex("48 8B 05 17 B2 E6 03"), "PointerLoad"),
    ("preMove render fade reset", 0x11A2CE6, bytes.fromhex("E8 65 79 97 00"), "RelativeCall"),
    ("sMhGUI notification closure copy", 0x1AE55C2, bytes.fromhex("E8 B9 63 76 FE"), "RelativeCall"),
    ("sMhGUI notification closure invoke", 0x1AD4B70, bytes.fromhex("48 8B 41 08 48 8B D1 48 8B 88 90 40 01 00"), "DirectReplace"),
    ("sMhGUI::eventCode", 0x1AE8130, bytes.fromhex("48 8B 81 A0 3F 01 00 48 85 C0 74 0C F6 40 0C 0E"), "DirectReplace"),
    ("phase 2 camera event participant", 0x11A9B75, bytes.fromhex("E8 B6 83 99 00"), "RelativeCall"),
    ("respawn audio event", 0x1B97737, bytes.fromhex("E8 C4 91 76 00"), "RelativeCall"),
    ("respawn audio transition", 0x1B9776B, bytes.fromhex("E8 B0 8C 76 00"), "RelativeCall"),
    ("PreMoveRenderOrigin", 0x11A42DD, bytes.fromhex("48 8B 0D 84 00 02 04"), "PointerLoad"),
    ("PreMoveRenderPosition", 0x11A4336, bytes.fromhex("48 8B 0D 2B 00 02 04"), "PointerLoad"),
    ("PlayerInitLightOutput", 0x203878E, bytes.fromhex("48 8B 05 D3 BB 18 03"), "PointerLoad"),
    ("PlayerLightOutput", 0x203A87C, bytes.fromhex("48 8B 0D E5 9A 18 03"), "PointerLoad"),
    ("PlayerLightScaleOutput", 0x203A95F, bytes.fromhex("48 8B 05 02 9A 18 03"), "PointerLoad"),
    ("CameraEventRenderOutput", 0x585B51, bytes.fromhex("48 8B 05 10 E8 C3 04"), "PointerLoad"),
    ("CameraEventDirtyStart", 0x585C5B, bytes.fromhex("48 8B 05 1E 85 A8 04"), "PointerLoad"),
    ("CameraEventDirtyEnd", 0x585B34, bytes.fromhex("48 8B 05 45 86 A8 04"), "PointerLoad"),
    ("CameraEventTransition", 0x585B45, bytes.fromhex("48 8B 0D 24 8F A8 04"), "PointerLoad"),
    ("CameraLensFallback", 0x129F848, bytes.fromhex("48 8B 05 B1 4B F2 03"), "PointerLoad"),
    ("CameraLensActive", 0x129F879, bytes.fromhex("48 8B 05 80 4B F2 03"), "PointerLoad"),
    ("uPlayer::respawn", 0x2035020, bytes.fromhex("48 89 74 24 18 57 48 83 EC 30 83 49 14 01"), "Trampoline"),
    ("PlMaster::cleanup", 0x11938D0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("PlMaster::preMove", 0x11A2860, bytes.fromhex("48 8B C4 55 57 48 8D A8 08 FF FF FF 48 81 EC E8 01 00 00"), "Trampoline"),
    ("sLED::recordArgument", 0x2738530, bytes.fromhex("4C 8B C9 3B 51 48 73 55 8B D2 48 C1 E2 05"), "DirectReplace"),
    ("sLED::submit", 0x2738390, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("cUnit filter draw dispatch", 0x2228E15, bytes.fromhex("49 8B C8 48 FF 60 60"), "DrawDispatch"),
    ("PlMaster::eventDemoMove", 0x1196A80, bytes.fromhex("40 53 48 83 EC 60 48 8B D9 E8 52 6A FF FF"), "Trampoline"),
    ("uPlayer::eventDemoMove", 0x20388D0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B D9 48 8B 0D 8C 55 FD 02"), "Trampoline"),
    ("PlMaster event render position", 0x1196CAE, bytes.fromhex("48 8B 0D B3 D6 02 04"), "PointerLoad"),
    ("PlMaster event render reload", 0x1196CFF, bytes.fromhex("48 8B 0D 62 D6 02 04"), "PointerLoad"),
    ("PlMaster::postCmd command update", 0x118E3DB, bytes.fromhex("E8 D0 27 0A 00"), "RelativeCall"),
    ("PlMaster::postMove", 0x119A390, bytes.fromhex("48 8B C4 55 57 48 8D 68 A1 48 81 EC D8 00 00 00"), "Trampoline"),
    ("DofFar output", 0x12ACAAE, bytes.fromhex("48 8B 05 B3 78 F1 03"), "PointerLoad"),
    ("DofNear output", 0x12ACABD, bytes.fromhex("48 8B 05 A4 78 F1 03"), "PointerLoad"),
    ("DofFarScale output", 0x12ACAD1, bytes.fromhex("48 8B 05 90 78 F1 03"), "PointerLoad"),
    ("DofNearScale output", 0x12ACAE5, bytes.fromhex("48 8B 05 7C 78 F1 03"), "PointerLoad"),
    ("DofResetFar output", 0x1FB1DDC, bytes.fromhex("48 8B 05 85 25 21 03"), "PointerLoad"),
    ("DofResetNear output", 0x1FB1DED, bytes.fromhex("48 8B 05 74 25 21 03"), "PointerLoad"),
    ("DofResetFarScale output", 0x1FB1DFE, bytes.fromhex("48 8B 05 63 25 21 03"), "PointerLoad"),
    ("DofResetNearScale output", 0x1FB1E0F, bytes.fromhex("48 8B 05 52 25 21 03"), "PointerLoad"),
    ("cActDie fade completion", 0x1750E37, bytes.fromhex("80 B8 00 02 00 00 00"), "ByteCompare"),
    ("sFade::move stop channel", 0x1A8A919, bytes.fromhex("E8 42 1B 54 FF"), "RelativeCall"),
    ("sFade::move advance channel", 0x1A8A933, bytes.fromhex("E8 18 1D 54 FF"), "RelativeCall"),
    ("uImagePlaneFilter::draw", 0x244C3E0, bytes.fromhex("48 8B C4 55 53 56 57 48 8D A8 E8 FB FF FF"), "Trampoline"),
    ("PlMaster::wideRange human delivery", 0x119F9FA, bytes.fromhex("E8 71 7B 80 00"), "RelativeCall"),
    ("PlMaster::catEntrust", 0x11960C0, bytes.fromhex("40 56 48 83 EC 40 48 8B F1 C6 81 79 4C 00 00 00"), "Trampoline"),
    ("uAiEm::consumeCombatState", 0x1BB7CF0, bytes.fromhex("40 53 48 83 EC 40 48 8B D9 E8 C2 DB FE FF"), "DirectReplace"),
    ("uAiEm::detachParent", 0x1BA5410, bytes.fromhex("40 53 48 83 EC 20 48 8B D9 48 83 C1 70 E8 DE 29 68 00"), "Trampoline"),
    ("uAiEm::~uAiEm", 0x1BA8E90, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("uAiEm::broadcastCombatState packet", 0x1BB4A08, bytes.fromhex("E8 A3 98 F5 FF"), "RelativeCall"),
    ("uEnemy::monsterNotice", 0x1CC5790, bytes.fromhex("48 85 D2 0F 84 16 02 00 00 48 89 5C 24 10"), "Trampoline"),
    ("sQuest immediate return msg 0x47", 0x1B6DE82, bytes.fromhex("41 FF 90 A0 00 00 00"), "VirtualCall"),
    ("sQuest return msg 0x47", 0x1B70587, bytes.fromhex("41 FF 90 A0 00 00 00"), "VirtualCall"),
    ("sQuest fail msg 0x47", 0x1B70A71, bytes.fromhex("41 FF 90 A0 00 00 00"), "VirtualCall"),
    ("sQuest abandon msg 0x47", 0x1B718F5, bytes.fromhex("41 FF 90 A0 00 00 00"), "VirtualCall"),
    ("sQuest update msg 0x47", 0x1B611B4, bytes.fromhex("41 FF 90 A0 00 00 00"), "VirtualCall"),
    ("cUserData::serializeSlot", 0x136BEF0, bytes.fromhex("48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20"), "Trampoline"),
    ("sMhPad::actionHeld", 0x1B166A0, bytes.fromhex("44 8B D2 4C 8B C1 85 D2 75 5E 8B 81 AC 0B 00 00"), "DirectReplace"),
    ("sMhKb::move", 0x0485D90, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sMhPad::resetRepeat", 0x1B16F60, bytes.fromhex("8B C2 48 81 C1 F0 11 00 00 48 69 D0 D0 08 00 00"), "Trampoline"),
    ("sMhPad::rawDownWithFallback", 0x1B16310, bytes.fromhex("40 53 48 83 EC 20 41 8B C1 4C 69 D0 D0 08 00 00"), "Trampoline"),
    ("sMhPad::rightTrigger", 0x1B16280, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sMhPad::rightY", 0x1B161B0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sMhPad::rightX", 0x1B160E0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sMhPad::rightMagnitude", 0x1B15FD0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sMhPad::leftTrigger", 0x1B15F40, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sMhPad::leftY", 0x1B15E70, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sMhPad::leftX", 0x1B15DA0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sMhPad::leftMagnitude", 0x1B15C90, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sPlayer tick submit tickets", 0x1B43825, bytes.fromhex("E8 86 4D 00 00"), "RelativeCall"),
    ("GUI cursor input", 0x1E359E0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("GUI keyboard input", 0x1E27300, bytes.fromhex("48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20"), "Trampoline"),
    ("GUI controller input", 0x1B28180, bytes.fromhex("48 8B C4 48 89 68 20 41 56 48 81 EC B0 00 00 00"), "Trampoline"),
    ("Camera input update", 0x10AA1A0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 18 48 89 74 24 20"), "Trampoline"),
    ("GUI pad update", 0x0544170, bytes.fromhex("40 57 48 83 EC 50 48 8B F9 48 8D 91 60 1D 00 00"), "Trampoline"),
    ("sMhMouse::actionTrigger", 0x0489550, bytes.fromhex("48 83 EC 08 4C 8B 05 FD AF D3 04 4C 8B C9"), "DirectReplace"),
    ("sMhMouse::actionRepeat", 0x04892A0, bytes.fromhex("48 89 5C 24 08 4C 8B C9 48 8B 0D A9 B2 D3 04"), "DirectReplace"),
    ("sMhMouse::actionRelease", 0x04891D0, bytes.fromhex("48 89 5C 24 08 4C 8B C9 48 8B 0D 79 B3 D3 04"), "DirectReplace"),
    ("sMhMouse::actionDown", 0x04890B0, bytes.fromhex("48 83 EC 08 4C 8B C9 48 8B 0D 9A B4 D3 04"), "DirectReplace"),
    ("sMhKb::rawActionTrigger", 0x0485CC0, bytes.fromhex("48 89 5C 24 08 44 8B DA 48 8B D9 48 8B 15 86 E8 D3 04"), "DirectReplace"),
    ("sMhKb::actionHeld", 0x0485A60, bytes.fromhex("4C 8B 05 F1 EA D3 04 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("sMhMouse::rawTrigger", 0x0489520, bytes.fromhex("4C 8B 05 31 B0 D3 04 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("sMhMouse::rawRepeat", 0x0489270, bytes.fromhex("4C 8B 05 E1 B2 D3 04 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("sMhMouse::rawRelease", 0x04891A0, bytes.fromhex("4C 8B 05 B1 B3 D3 04 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("sMhMouse::rawDown", 0x0489080, bytes.fromhex("4C 8B 05 D1 B4 D3 04 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("sMhKb::uiTrigger", 0x0485C80, bytes.fromhex("48 8B 05 D1 E8 D3 04 F6 80 68 0E 00 00 01"), "DirectReplace"),
    ("sMhKb::uiDown", 0x0485A20, bytes.fromhex("48 8B 05 31 EB D3 04 F6 80 68 0E 00 00 01"), "DirectReplace"),
    ("sMhKb::actionRepeat", 0x0485B40, bytes.fromhex("4C 8B 05 11 EA D3 04 4C 8B C9 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("sMhKb::actionRelease", 0x0485AF0, bytes.fromhex("4C 8B 05 61 EA D3 04 4C 8B C9 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("sMhKb::actionTrigger", 0x0485D40, bytes.fromhex("4C 8B 05 11 E8 D3 04 4C 8B C9 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("sMhKb::actionDown", 0x0485AA0, bytes.fromhex("4C 8B 05 B1 EA D3 04 4C 8B C9 41 8B 80 58 0E 00 00"), "DirectReplace"),
    ("sMhMouse::rawActionTrigger", 0x0489670, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("sMhMouse::actionHeld", 0x0489030, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 30 0F 29 74 24 20"), "Trampoline"),
    ("sMhPad::setRepeat", 0x1B17050, bytes.fromhex("8B 44 24 28 4C 69 C0 1A 01 00 00 8B C2 4C 03 C0"), "Trampoline"),
    ("sMhPad::setUiMask", 0x1B16FE0, bytes.fromhex("8B C2 48 69 D0 D0 08 00 00 8B 84 0A 58 0E 00 00"), "Trampoline"),
    ("sMhPad::setInputMask", 0x1B16F80, bytes.fromhex("44 8B CA 41 8B C0 48 69 D0 D0 08 00 00 48 03 D1"), "Trampoline"),
    ("sMhPad::actionTrigger", 0x1B16860, bytes.fromhex("41 8B C0 4C 8B C9 4C 69 C0 D0 08 00 00 85 D2"), "Trampoline"),
    ("sMhPad::actionRepeat", 0x1B16800, bytes.fromhex("41 8B C0 4C 8B C9 4C 69 C0 D0 08 00 00 85 D2"), "Trampoline"),
    ("sMhPad::actionRelease", 0x1B167A0, bytes.fromhex("41 8B C0 4C 8B C9 4C 69 C0 D0 08 00 00 85 D2"), "Trampoline"),
    ("sMhPad::actionDown", 0x1B16640, bytes.fromhex("41 8B C0 4C 8B C9 4C 69 C0 D0 08 00 00 85 D2"), "Trampoline"),
    ("sMhPad::uiTrigger", 0x1B16580, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("sMhPad::uiDown", 0x1B164C0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("sMhPad::rawTriggerWithoutFallback", 0x1B16490, bytes.fromhex("41 8B C1 4C 69 D0 D0 08 00 00 8B C2 4C 03 D1"), "Trampoline"),
    ("sMhPad::rawTrigger", 0x1B16420, bytes.fromhex("40 53 48 83 EC 20 41 8B C1 41 8B D8 4C 69 D0 D0 08 00 00"), "Trampoline"),
    ("sMhPad::rawRepeat", 0x1B163B0, bytes.fromhex("40 53 48 83 EC 20 41 8B C1 4C 69 D0 D0 08 00 00"), "Trampoline"),
    ("sMhPad::rawDown", 0x1B16380, bytes.fromhex("41 8B C1 4C 69 D0 D0 08 00 00 8B C2 4C 03 D1"), "Trampoline"),
    ("sUserData::packSlots", 0x1B8EEF0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 30 48 8B 41 78"), "Trampoline"),
    ("sMhPad::move", 0x1B168C0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("sQuest::monsterStat1709C", 0x1B4D830, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sQuest::monsterStat170D0", 0x1B4D680, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 83 79 38 02"), "Trampoline"),
    ("sQuest::monsterStat1708C", 0x1B4D4F0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("sQuest::publishStats", 0x1B6DF30, bytes.fromhex("40 57 48 83 EC 20 48 8B F9 BA 80 00 00 00"), "Trampoline"),
    ("sQuest::inc170B0", 0x1B4D730, bytes.fromhex("83 79 38 02 75 1B 83 79 54 02 75 15 41 83 F8 04"), "DirectReplace"),
    ("sQuest::addElapsed", 0x1B4D490, bytes.fromhex("83 79 38 02 75 2A 83 79 54 02 75 24 48 8B 05 A5 6C 67 03"), "DirectReplace"),
    ("sQuest::inc17108", 0x1B4D890, bytes.fromhex("83 79 38 02 75 1A 83 79 54 02 75 14 83 FA 04"), "DirectReplace"),
    ("sQuest::inc17128", 0x1B4D760, bytes.fromhex("83 79 38 02 75 1A 83 79 54 02 75 14 83 FA 04"), "DirectReplace"),
    ("sQuest::inc170E8", 0x1B4D900, bytes.fromhex("83 79 38 02 75 11 83 79 54 02 75 0B FF 81 E8 70 01 00"), "DirectReplace"),
    ("sQuest::inc170DC", 0x1B4D8E0, bytes.fromhex("83 79 38 02 75 11 83 79 54 02 75 0B FF 81 DC 70 01 00"), "DirectReplace"),
    ("sQuest::inc17100", 0x1B4D7B0, bytes.fromhex("83 79 38 02 75 11 83 79 54 02 75 0B FF 81 00 71 01 00"), "DirectReplace"),
    ("sQuest::inc170EC", 0x1B4D790, bytes.fromhex("83 79 38 02 75 11 83 79 54 02 75 0B FF 81 EC 70 01 00"), "DirectReplace"),
    ("sQuest::inc170FC", 0x1B4D710, bytes.fromhex("83 79 38 02 75 11 83 79 54 02 75 0B FF 81 FC 70 01 00"), "DirectReplace"),
    ("sQuest::inc170F0", 0x1B4D6F0, bytes.fromhex("83 79 38 02 75 11 83 79 54 02 75 0B FF 81 F0 70 01 00"), "DirectReplace"),
    ("sQuest::inc170F4", 0x1B4D6D0, bytes.fromhex("83 79 38 02 75 11 83 79 54 02 75 0B FF 81 F4 70 01 00"), "DirectReplace"),
    ("sQuest::inc170F8", 0x1B4D4D0, bytes.fromhex("83 79 38 02 75 11 83 79 54 02 75 0B FF 81 F8 70 01 00"), "DirectReplace"),
    ("PlMaster::sendItemPresentRequest", 0x119FCE0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("PlMaster::sendPacket", 0x119FDE0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18"), "Trampoline"),
    ("uAiEm::calcSearchRate", 0x1BAA560, bytes.fromhex("48 89 5C 24 08 44 89 44 24 18 55 56 57 41 54"), "Trampoline"),
    ("RadialCraftCanMake", 0x18BC610, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("RadialCraftSetup", 0x10BD0F0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B F9 41 8B D8"), "Trampoline"),
    ("RadialCraftRun", 0x10BD6C0, bytes.fromhex("48 8B C4 48 89 58 10 48 89 70 18 55 57 41 56"), "Trampoline"),
    ("ShowDamageNumberRouter", 0x1CC6010, bytes.fromhex("48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 81 EC D0 00 00 00"), "Trampoline"),
    ("uGUIHudItemWindow::paintAmmo", 0x1E2E850, bytes.fromhex("40 53 41 54 41 57 48 83 EC 50 48 8B 81 48 45 00 00"), "Trampoline"),
    ("uWp02::move", 0x211F780, bytes.fromhex("4C 8B DC 57 48 83 EC 60 48 8B 81 B0 09 00 00"), "Trampoline"),
    ("uWp10Insect::move (outer)", 0x213CA40, bytes.fromhex("40 57 48 81 EC 90 00 00 00 8B 91 48 0A 00 00"), "Trampoline"),
    ("uHumanClaw::init", 0x0AD8FD0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("uHumanClaw::move", 0x0AD9BC0, bytes.fromhex("40 53 57 48 83 EC 28 48 8B 91 30 18 00 00"), "Trampoline"),
    ("uShellAskill016Dodge::onMessage", 0x2077A30, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("PlMaster::updateAimEffect camera fade", 0x11A6AB2, bytes.fromhex("E8 99 02 00 00"), "RelativeCall"),
    ("PlMaster::updateAimEffect cross-player fade", 0x11A6CDF, bytes.fromhex("E8 FC 8E 0F 00"), "RelativeCall"),
    ("cPlCameraEvent::end monster camera flag", 0x0585BA9, bytes.fromhex("E8 F2 06 F4 FF"), "RelativeCall"),
    ("uWp12::updateScopeZoom", 0x21474E0, bytes.fromhex("48 89 5C 24 10 57 48 83 EC 70 8B 81 38 28 00 00"), "Trampoline"),
    ("cpObjCollision::getCollNode", 0x12DC780, bytes.fromhex("40 53 48 83 EC 20 8B C2 48 8D 1C C1 48 8B 8B D0 00 00 00"), "Trampoline"),
    ("cPlCameraController::move", 0x12A0530, bytes.fromhex("4C 8B DC 55 56 49 8D 6B B8 48 81 EC 38 01 00 00"), "Trampoline"),
    ("uAnimal036::updateAimCol", 0x1BF2D80, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 30 48 8B F9 32 DB"), "Trampoline"),
    ("uAnimal036::onMessage", 0x1BF2C70, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B 02 48 8B D9"), "Trampoline"),
    ("PlMaster::updateSlingerAimFlags", 0x11A46A0, bytes.fromhex("40 57 48 83 EC 70 48 8B F9 BA 83 00 00 00"), "Trampoline"),
    ("sCamera::setActiveCamRaw", 0x0245CE0, bytes.fromhex("40 57 48 83 EC 20 80 79 30 00 48 89 5C 24 30 48 8B D9"), "Trampoline"),
    ("sMhCamera::blendToCam", 0x1AC3840, bytes.fromhex("48 8B 81 B0 1D 00 00 4C 8B DA 4C 8B D1 48 85 C0"), "Trampoline"),
    ("sMhCamera::returnToMainPlayerCam", 0x1AC38D0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B 81 B0 1D 00 00"), "Trampoline"),
    ("sMhCamera::returnToMainPlayerCam2", 0x1AC4CE0, bytes.fromhex("48 89 5C 24 10 56 48 83 EC 20 48 8B D9 48 8B F2"), "Trampoline"),
    ("sMhCamera::returnToMainPlayerCamInstant", 0x1AC4DD0, bytes.fromhex("40 53 48 83 EC 40 F3 0F 10 05 92 B0 38 01"), "Trampoline"),
    ("sWwiseBgmManager::move", 0x1B96DA0, bytes.fromhex("40 53 56 41 55 48 83 EC 60 48 8B 51 50 4C 8B E9"), "Trampoline"),
    ("sWwiseSpacialData::move", 0x1B9DF60, bytes.fromhex("48 89 5C 24 10 57 48 83 EC 20 80 B9 79 0F 00 00 01"), "Trampoline"),
    ("uGuiHudSlinger::applyMsg", 0x1E5AE00, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20"), "Trampoline"),
    ("cCamShakeMgr::update", 0x028A300, bytes.fromhex("48 8B C4 55 41 56 48 81 EC 98 00 00 00 48 89 58 10"), "Trampoline"),
    ("sCamera::worldToScreen", 0x13A5AD0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 55 57 41 56"), "Trampoline"),
    ("sMhGUI::hidePopIcon", 0x1AD94B0, bytes.fromhex("40 53 48 83 EC 20 80 79 30 00 48 8B D9 75 09"), "DirectReplace"),
    ("sMhGUI::showPopIcon", 0x1AE9260, bytes.fromhex("48 89 5C 24 10 57 48 83 EC 40 48 8B D9 48 8B FA"), "Trampoline"),
    ("sMhWwiseManager::updateListener", 0x1B20A10, bytes.fromhex("48 89 5C 24 08 55 48 8D 6C 24 A0 48 81 EC 60 01 00 00"), "Trampoline"),
    ("uMhGUI::move", 0x1FB6A70, bytes.fromhex("40 53 48 83 EC 40 8B 81 04 1D 00 00 48 8B D9"), "Trampoline"),
    ("uMhGUI::moveAfter", 0x1FB72D0, bytes.fromhex("48 8B C4 48 89 58 20 55 48 8D 68 B8 48 81 EC 40 01 00 00"), "Trampoline"),
    ("sMhGUI::processRadialItem", 0x1AEA0F0, bytes.fromhex("40 57 48 83 EC 50 48 89 5C 24 68 48 8B F9 48 89 74 24 48"), "Trampoline"),
    ("sMhGUI::updateItemBar", 0x1AE99C0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57"), "Trampoline"),
    ("sMhCamera::move", 0x1AC42F0, bytes.fromhex("48 8B C4 48 89 58 20 55 48 8D 68 B8 48 81 EC 40 01 00 00"), "Trampoline"),
    ("uNewDofFilter::draw", 0x24233B0, bytes.fromhex("40 53 57 41 57 48 83 EC 20 80 B9 DD 01 00 00 00"), "Trampoline"),
    ("uRadialBlurFilter::draw", 0x2481900, bytes.fromhex("48 89 5C 24 10 48 89 6C 24 18 57 48 83 EC 30"), "Trampoline"),
    ("uDepthColorFilter::draw", 0x1C27A40, bytes.fromhex("40 53 55 57 48 81 EC 70 04 00 00 48 8B 9A D0 01 00 00"), "Trampoline"),
    ("sCamera::draw", 0x228E770, bytes.fromhex("48 89 5C 24 10 48 89 6C 24 18 56 41 54 41 55"), "Trampoline"),
    ("PlMaster::readPadIntoVPad", 0x11A9C50, bytes.fromhex("48 8B C4 48 89 58 10 48 89 68 18 48 89 70 20"), "Trampoline"),

    (
        "sActBtn::move",
        0x1A42F50,
        bytes([0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x57, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "sActBtn::pushCandidate",
        0x1A43690,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "sActBtnHud::reset",
        0x0CE4680,
        bytes([0x33, 0xC0, 0x48, 0xC7, 0x41, 0x20, 0x00, 0x00, 0x80, 0x3F, 0x48, 0x89, 0x41, 0x18]),
        "Trampoline",
    ),
    (
        "sActBtnHud::setVis",
        0x0CE4780,
        bytes([0x4C, 0x8B, 0x41, 0x30, 0x4D, 0x85, 0xC0, 0x74, 0x1E, 0x41, 0xF6, 0x40, 0x0C, 0x0E]),
        "DirectReplace",
    ),
    (
        "sMhGUI::actBtnCycleIcon",
        0x1AE4230,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x48, 0x8D, 0x6C, 0x24, 0xA9, 0x48, 0x81, 0xEC, 0xF0, 0x00, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "sOtomo::showActBtnPopup",
        0x1B37640,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18]),
        "Trampoline",
    ),
    (
        "sPlayer::getMainPlayer",
        0x1B42010,
        bytes([0x45, 0x33, 0xC9, 0x4C, 0x8D, 0x41, 0x50, 0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "sPlayer::tick",
        0x1B42FD0,
        bytes([0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18]),
        "Trampoline",
    ),
    (
        "sPlayer::isMainPlayer",
        0x1B42DA0,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x85, 0xD2, 0x75, 0x08]),
        "DirectReplace",
    ),
    (
        "sPlayer::setAreaSlot",
        0x1B463A0,
        bytes([0x45, 0x33, 0xD2, 0x4C, 0x8D, 0x49, 0x50, 0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "uPlayer::init",
        0x2037B50,
        bytes([0x40, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x91, 0x00, 0x26, 0x01, 0x00]),
        "Trampoline",
    ),
    (
        "uPlayer::move",
        0x20397F0,
        bytes([0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18]),
        "Trampoline",
    ),
    (
        "uPlayer::lateMove",
        0x20402D0,
        bytes([0x48, 0x8B, 0xC4, 0x53, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x68, 0x48, 0x89, 0x78, 0x18]),
        "Trampoline",
    ),
    (
        "uPlayer::onMessage",
        0x2042140,
        bytes([
            0x40, 0x55, 0x56, 0x41, 0x56, 0x48, 0x8D, 0xAC, 0x24, 0xB0,
            0xFE, 0xFF, 0xFF, 0x48, 0x81, 0xEC, 0x50, 0x02, 0x00, 0x00,
        ]),
        "Trampoline",
    ),
    (
        "cUnit::execMovePhase2",
        0x2228F20,
        bytes([0x83, 0x79, 0x0C, 0x08, 0x75, 0x24, 0xF6, 0x41, 0x14, 0x01, 0x74, 0x1E, 0x48, 0x8B]),
        "DirectReplace",
    ),
    (
        "uShellBase::onMessage",
        0x2080810,
        bytes([0x40, 0x55, 0x53, 0x57, 0x48, 0x8B, 0xEC, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x8B, 0x02]),
        "Trampoline",
    ),
    (
        "uGUICraft::executeCraft",
        0x10BC470,
        bytes([0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x80, 0xB9, 0x7D, 0x2B, 0x00, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "uPlayer::resetState",
        0x2045350,
        bytes([
            0x48, 0x8B, 0xC4, 0x55, 0x53, 0x57, 0x41, 0x54, 0x48, 0x8D, 0x68, 0xA1,
            0x48, 0x81, 0xEC, 0xE8, 0x00, 0x00, 0x00,
        ]),
        "Trampoline",
    ),
    (
        "uPlayer::hitstopTrigger",
        0x2035720,
        bytes([0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "cEmDamageCheck::onlineAuth",
        0x02C48B0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18]),
        "Trampoline",
    ),
    (
        "uEnemy::sendShellBreakableDmg",
        0x1CC9870,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x60]),
        "Trampoline",
    ),
    (
        "uPlayer::getHmControllerIfMainPlayer",
        0x19A5610,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0xD1]),
        "DirectReplace",
    ),
    (
        "uPlayer::getPlSlave",
        0x19A5680,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x85, 0xC9, 0x74, 0x28]),
        "DirectReplace",
    ),
    (
        "uPlayer::getPlSlave2",
        0x19A56C0,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x85, 0xC9, 0x74, 0x20]),
        "DirectReplace",
    ),
    (
        "cHumanController::canEvalTransitions",
        0x118D510,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x91, 0x90, 0x0D, 0x00, 0x00, 0x48, 0x8B, 0xD9]),
        "DirectReplace",
    ),
    (
        "aStage::Finalize",
        0x0249C10,
        bytes([0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0x5C, 0x24, 0x30, 0x48, 0x89, 0x74, 0x24, 0x40]),
        "Trampoline",
    ),
    (
        "aLobby::Finalize",
        0x025C710,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "uPlayer::requestGesture",
        0x20449D0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "PlMaster::requestItem",
        0x11A1140,
        bytes([0x4C, 0x8B, 0x81, 0xB0, 0x0D, 0x00, 0x00, 0x41, 0x8B, 0x80, 0x24, 0x26, 0x01, 0x00]),
        "Trampoline",
    ),
    (
        "sTime::killEffects",
        0x1B83340,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x99, 0x90, 0x00, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "sMhGUI::selectAmmoItem",
        0x1ADEA90,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0xFA, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "uPlayer::consumeItem",
        0x1F7BEE0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0xEA, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "sItem::modifyItemPouch",
        0x18951E0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18]),
        "Trampoline",
    ),
    (
        "uWp11::move",
        0x2144210,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x50]),
        "Trampoline",
    ),
    (
        "uWp11::lateMove",
        0x2144EC0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "uWpBowgun::move",
        0x214DFA0,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0x6C, 0x24, 0x38, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "uGimmick::onMessage",
        0x1CEC870,
        bytes([
            0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55,
            0x48, 0x8D, 0xAC, 0x24, 0x10, 0xFF, 0xFF, 0xFF,
        ]),
        "Trampoline",
    ),
    (
        "uGm000::onMessage",
        0x1CF31C0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "uEnemy::onMessage",
        0x1CC80F0,
        bytes([
            0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55,
            0x48, 0x8D, 0x6C, 0x24, 0xF0,
        ]),
        "Trampoline",
    ),
    (
        "uEmDetachParts::onMessage",
        0x1C88B70,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9]),
        "Trampoline",
    ),
    (
        "uEnemy::lifeRideRequest",
        0x1CC6980,
        bytes([0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x70, 0xF6, 0x42, 0x60, 0x01]),
        "Trampoline",
    ),
    (
        "cButtonMessage::cancelSlot1",
        0x179F400,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x83, 0xB9, 0x34, 0x02, 0x00, 0x00, 0x02, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "sActBtn::unregister",
        0x1A42A70,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x80, 0x79, 0x30, 0x00]),
        "Trampoline",
    ),
    (
        "sPlayer::regStickShell",
        0x1B45600,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x20, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57]),
        "Trampoline",
    ),
    (
        "save::setTutorialBit",
        0x1360DA0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "uShellPlSetBomb::detonate",
        0x20F6B50,
        bytes([0x40, 0x53, 0x56, 0x41, 0x55, 0x41, 0x57, 0x48, 0x81, 0xEC, 0x58, 0x01, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "uWp00_01::move",
        0x211C410,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x83, 0xB9, 0x00, 0x1D, 0x00, 0x00, 0x0A]),
        "Trampoline",
    ),
    (
        "uWp01::move",
        0x211E3A0,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x91, 0xB0, 0x09, 0x00, 0x00, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "uWp08::move",
        0x21237B0,
        bytes([0x40, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x0F, 0x29, 0x7C, 0x24, 0x40, 0x48, 0x8B, 0xF9]),
        "Trampoline",
    ),
    (
        "uWp04::move",
        0x2126400,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x50, 0x0F, 0x29, 0x74, 0x24, 0x40]),
        "Trampoline",
    ),
    (
        "uWp05::move",
        0x2128C20,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x91, 0xB0, 0x09, 0x00, 0x00, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "uWp06::move",
        0x212A910,
        bytes([0x48, 0x8B, 0xC4, 0x53, 0x55, 0x57, 0x41, 0x55, 0x48, 0x81, 0xEC, 0xE8, 0x00, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "uWp07::move",
        0x212DED0,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x8B, 0x81, 0xB0, 0x09, 0x00, 0x00, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "uWp09A::move",
        0x2131CC0,
        bytes([0x48, 0x8B, 0xC4, 0x55, 0x57, 0x41, 0x54, 0x48, 0x8D, 0xA8, 0x58, 0xFE, 0xFF, 0xFF]),
        "Trampoline",
    ),
    (
        "uWp09B::move",
        0x2133A70,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xD9, 0x4C, 0x89, 0xB4, 0x24, 0x88, 0x00, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "uWp10::move",
        0x2136400,
        bytes([0x48, 0x8B, 0xC4, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x89, 0x58, 0x08, 0x48, 0x8B, 0xF9]),
        "Trampoline",
    ),
    (
        "uWp10Insect::move",
        0x213D3D0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x55, 0x57, 0x41, 0x57]),
        "Trampoline",
    ),
    (
        "sMhNetwork::dispatchPacket",
        0x1B0DF00,
        bytes([0x40, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xEC, 0x90, 0x04, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "sPlayer::endStickShell",
        0x1B45DF0,
        bytes([0x40, 0x55, 0x57, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xEA, 0x48, 0x8B, 0xF9]),
        "Trampoline",
    ),
    (
        "sMhPad::rumbleB",
        0x1B16EE0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0xFA]),
        "Trampoline",
    ),
    (
        "sMhGUI::notify",
        0x1AE5300,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18]),
        "Trampoline",
    ),
    (
        "sMhGUI::popup",
        0x1ADD370,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30]),
        "Trampoline",
    ),
    (
        "sMhGUI::popup2",
        0x1AD6070,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x55, 0x57, 0x41, 0x56]),
        "Trampoline",
    ),
    (
        "sMhGUI::itemToast",
        0x1AD5FC0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xF9]),
        "Trampoline",
    ),
    (
        "sMhGUI::openStartMenu",
        0x1192410,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18]),
        "Trampoline",
    ),
    (
        "sMhGUI::displayPopup",
        0x1AE33D0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x48, 0x8D, 0x6C, 0x24, 0xF0, 0x48, 0x81, 0xEC, 0x10, 0x01, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "sScreenBlur::setA",
        0x0FCC4C0,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x33, 0xC0, 0xF3, 0x0F, 0x11, 0x49, 0x30, 0x48, 0x89, 0x41, 0x34]),
        "Trampoline",
    ),
    (
        "sScreenBlur::setB",
        0x0FCC500,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x33, 0xFF, 0xF3, 0x0F, 0x11, 0x49, 0x34]),
        "Trampoline",
    ),
    (
        "cFade::startFade",
        0x0FCC550,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF3, 0x0F, 0x11, 0x49, 0x34, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    ("cActDie::onUpdate", 0x1750D60, bytes.fromhex("40 53 48 83 EC 30 48 8B D9 33 D2 48 8B 49 28"), "Trampoline"),
    ("sPlayer::clearGuideTarget", 0x1B30AA0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 83 B9 B0 7D 00 00 00"), "Trampoline"),
    ("uGmBattery::move", 0x102BF80, bytes.fromhex("48 89 5C 24 08 48 89 74 24 18 57 48 83 EC 70"), "Trampoline"),
    ("uGm030_008::onMessage", 0x100A640, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B FA 48 8B D9"), "Trampoline"),
    ("uGm030_201::onMessage", 0x0A7DC20, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B 02 48 8B D9"), "Trampoline"),
    ("uGm034::onMessage", 0x1010DB0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B 02 48 8B D9"), "Trampoline"),
    ("uGm174_600/602::onMessage", 0x0A99BF0, bytes.fromhex("48 89 5C 24 08 57 48 83 EC 20 48 8B 02 48 8B D9"), "Trampoline"),
    (
        "sChat::autoShoutout",
        0x1A52450,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30]),
        "Trampoline",
    ),
    (
        "sChat::showMessage",
        0x1A540D0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0xC0, 0x01, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "sChat::wideRangeMsg",
        0x1A55880,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "save::unlockGuildCardBit",
        0x1367B60,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "save::recordItemFound",
        0x1351920,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "sQuest::incItemUsed",
        0x1B4D920,
        bytes([0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81]),
        "DirectReplace",
    ),
    (
        "sQuest::incStatByIdx",
        0x1B4D8C0,
        bytes([0x83, 0x79, 0x38, 0x02, 0x75, 0x19, 0x83, 0x79, 0x54, 0x02, 0x75, 0x13, 0x85, 0xD2]),
        "DirectReplace",
    ),
    (
        "sQuest::addStatD8",
        0x1B4D7D0,
        bytes([0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0x01, 0x91]),
        "DirectReplace",
    ),
    (
        "sQuest::recordMount",
        0x1B4D7F0,
        bytes([0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81]),
        "DirectReplace",
    ),
    (
        "sQuest::incStatE0",
        0x1B4D810,
        bytes([0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81]),
        "DirectReplace",
    ),
    (
        "cYokuryuWarp::onEnter",
        0x0EF6FB0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x7C, 0x24, 0x10, 0x55, 0x48, 0x8B, 0xEC]),
        "Trampoline",
    ),
    (
        "cPlayerCommandController::calcStickDir",
        0x122EF00,
        bytes([
            0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x7B, 0x18, 0x55, 0x49, 0x8D,
            0x6B, 0xE8, 0x48, 0x81, 0xEC, 0x10, 0x01, 0x00, 0x00,
        ]),
        "Trampoline",
    ),
    (
        "cActUseItemModoridama::onUpdate",
        0x17A8040,
        bytes([0x40, 0x55, 0x53, 0x48, 0x8D, 0x6C, 0x24, 0xB8, 0x48, 0x81, 0xEC, 0x48, 0x01, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "sUserData::getSelectedSave",
        0x1B8DBB0,
        bytes([0x48, 0x63, 0x81, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x69, 0xC0, 0x00, 0xCC, 0x26, 0x00]),
        "Trampoline",
    ),
    (
        "uAiEm::setTargetCombatState",
        0x1BB4B60,
        bytes([0x40, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x41, 0x8B, 0xF8]),
        "Trampoline",
    ),
    (
        "cActGesture::onEval",
        0x1932C80,
        bytes([
            0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x28,
            0x48, 0x8B, 0xD9, 0xC6, 0x41, 0x35, 0x00,
        ]),
        "Trampoline",
    ),
    (
        "cActPose::onEval",
        0x1932FF0,
        bytes([
            0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20,
            0x48, 0x8B, 0x51, 0x28, 0x48, 0x8B, 0xD9,
        ]),
        "Trampoline",
    ),
    (
        "cCamShakeMgr::stop",
        0x028A240,
        bytes([0x8B, 0xC2, 0x48, 0x83, 0xC1, 0x10, 0x48, 0x8D, 0x14, 0x40, 0x48, 0xC1, 0xE2, 0x07]),
        "Trampoline",
    ),
    (
        "cPlCameraController::sub99B50",
        0x1299B50,
        bytes([
            0x4C, 0x8B, 0xDC, 0x55, 0x41, 0x56, 0x49, 0x8D, 0x6B, 0xB8,
            0x48, 0x81, 0xEC, 0x38, 0x01, 0x00, 0x00,
        ]),
        "Trampoline",
    ),
    (
        "cPlCameraController::updateAutoTarget",
        0x12A30D0,
        bytes([
            0x40, 0x55, 0x56, 0x48, 0x8D, 0xAC, 0x24, 0xE8, 0xFE, 0xFF,
            0xFF, 0x48, 0x81, 0xEC, 0x18, 0x02, 0x00, 0x00,
        ]),
        "Trampoline",
    ),
    (
        "cPlCameraController::readMouseDelta",
        0x12AB750,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x50]),
        "Trampoline",
    ),
    (
        "cPlCameraController::updateRenderDof",
        0x12ABAC0,
        bytes([
            0x40, 0x55, 0x53, 0x57, 0x48, 0x8D, 0x6C, 0x24, 0xB9, 0x48,
            0x81, 0xEC, 0xD0, 0x00, 0x00, 0x00,
        ]),
        "Trampoline",
    ),
    (
        "sMhCamera::clearAllShakes",
        0x1AC4EF0,
        bytes([0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x30, 0x00, 0x48, 0x89, 0x5C, 0x24, 0x30]),
        "Trampoline",
    ),
    (
        "sMhCamera::addShake",
        0x1AC5010,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "uMhCamera::move",
        0x1FA11A0,
        bytes([0x40, 0x53, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x8B, 0x81, 0xB0, 0x17, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "CmdRStick::setKbAxes",
        0x122E270,
        bytes([0xF3, 0x0F, 0x10, 0x15, 0xF8, 0x1B, 0xC2, 0x01, 0x45, 0x84, 0xC0, 0x74, 0x05, 0x0F, 0x28, 0xCA]),
        "DirectReplace",
    ),
    (
        "sQuest::incStatAction",
        0x1B4D650,
        bytes([0x83, 0x79, 0x38, 0x02, 0x75, 0x1A, 0x83, 0x79, 0x54, 0x02, 0x75, 0x14, 0x83, 0xFA, 0x04]),
        "DirectReplace",
    ),
    (
        "sMhTelemetry::record",
        0x2738590,
        bytes([0x4C, 0x8B, 0xC1, 0x3B, 0x51, 0x48, 0x73, 0x53, 0x8B, 0xD2, 0x48, 0xC1, 0xE2, 0x05]),
        "DirectReplace",
    ),
    (
        "sPlayer::notifyHitA",
        0x1B40E70,
        bytes([
            0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20,
            0x48, 0x8D, 0xB9, 0x28, 0xB8, 0x00, 0x00,
        ]),
        "Trampoline",
    ),
    (
        "sPlayer::notifyHitB",
        0x1B41000,
        bytes([
            0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20,
            0x48, 0x8D, 0xB9, 0xC8, 0xBC, 0x00, 0x00,
        ]),
        "Trampoline",
    ),
    (
        "sQuest::addMonsterDamage",
        0x1B4D550,
        bytes([0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "uAiEm::broadcastCombatState",
        0x1BB4870,
        bytes.fromhex("89 54 24 10 48 89 4C 24 08 53 57 41 54 48 83 EC 70"),
        "Trampoline",
    ),
    (
        "uAiEm::notifyAlertState",
        0x1BB4D10,
        bytes.fromhex("48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 20"),
        "Trampoline",
    ),
    (
        "PlMaster::phase2CamAndFilter",
        0x11A9AB0,
        bytes.fromhex("40 53 48 83 EC 20 48 8B D9 48 81 C1 10 14 00 00"),
        "Trampoline",
    ),
    (
        "sMhRender::resolveDisplay",
        0x22979F0,
        bytes.fromhex("48 8B C4 55 53 56 57 48 8D 68 A1 48 81 EC B8 00 00 00"),
        "Trampoline",
    ),
    (
        "cRenderDevice::Present",
        0x23AA290,
        bytes.fromhex("48 89 5C 24 18 48 89 7C 24 20 41 56 48 81 EC 80 00 00 00"),
        "Trampoline",
    ),
]

# Vtable-only methods missing from the static mhw.db functions table.
VTABLE_ONLY_HOOK_RVAS = {
    0x20EB430,  # uShellPlGunLanceShot::vft[+0x1D0] (WSB stake beacon spawn)
    0x20EBDB0,  # uShellPlGunLanceShot::phase2
    0x2143E90,  # uWp11::init
    0x211F780,
    0x213CA40,
    0x0AD9BC0,
    0x24233B0,  # uNewDofFilter::draw
    0x2481900,  # uRadialBlurFilter::draw
    0x1C27A40,  # uDepthColorFilter::draw
    0x17A8040,  # cActUseItemModoridama::onUpdate
    0x1B96DA0,  # sWwiseBgmManager::move
    0x1FA11A0,  # uMhCamera::move
    0x10AB3D0,  # uGUIRadialShortcut::refreshItemsThunk
    0x1B448C0,  # sPlayer::onNetworkMemberJoin
}

INSTRUCTION_CALL_PARENTS = {
    0x102C137: (0x102BF80,),
    0x102C143: (0x102BF80,),
    **dict.fromkeys((0x1CF322E, 0x1CF3280, 0x1CF3265, 0x1CF325F), (0x1CF31C0,)),
    **dict.fromkeys((0x1CF3A2C, 0x1CF3A26, 0x1CF37F5, 0x1CF3A33, 0x1CF3817,
                     0x1CF38E8, 0x1CF3A46, 0x1CF3D78), (0x1CF37E0,)),
}

# (containing function, original call target) for each RelativeCall hook.
RELATIVE_CALL_TARGETS = {
    0x21040C2: (0x2104030, 0x2038C30),
    0x21040D7: (0x2104030, 0x2038C30),
    0x2128830: (0x2128790, 0x1B42DA0),
    0x18955B5: (0x18951E0, 0x1ADFF80),
    0x1898E27: (0x18989E0, 0x1B74020),
    0x1898F2E: (0x18989E0, 0x1894CA0),
    0x0AFE965: (0x0AFE790, 0x134A110),
    0x1FEAC76: (0x1FEAC50, 0x1B8DBB0),
    0x1B48675: (0x1B485B0, 0x19A81E0),
    0x2147619: (0x21474E0, 0x488890),
    0x2147597: (0x21474E0, 0x488890),
    0x125A419: (0x1259D60, 0x1B34540),
    0x11B3899: (0x11B3630, 0x1B4D8C0),
    0x11B3876: (0x11B3630, 0x1A55880),
    0x11B37F9: (0x11B3630, 0x1A52450),
    0x210F134: (0x210E8C0, 0x1B42010),
    0x210F120: (0x210E8C0, 0x1B42DA0),
    0x2103F23: (0x2103EF0, 0x19A5610),
    0x4D34CA: (0x4D32E0, 0x1CC9450),
    0x4C6081: (0x4C6050, 0x1B42DA0),
    0x1CFC95D: (0x1CFC840, 0x1B42010),
    0x211636C: (0x2116310, 0x1B42DA0),
    0x1AD9DC9: (0x1AD9D20, 0x1FB7CF0),
    0x1786DBF: (0x1786A80, 0x177F090),
    0x1786DB8: (0x1786A80, 0x177EEE0),
    0x11B378D: (0x11B3630, 0x1B42DA0),
    0x1259F11: (0x1259D60, 0x1B42DA0),
    0x125A36F: (0x1259D60, 0x1B42DA0),
    0x125A3B0: (0x1259D60, 0x1B42DA0),
    0x172E645: (0x172E620, 0x1B42DA0),
    0x172E711: (0x172E680, 0x1B42DA0),
    0x1746774: (0x17465D0, 0x1B42DA0),
    0x17489A3: (0x1748860, 0x1B42DA0),
    0x174B38B: (0x174B0A0, 0x1B42DA0),
    0x17542D8: (0x1754270, 0x1B42DA0),
    0x1766252: (0x1766200, 0x1B42DA0),
    0x1769FCA: (0x1769FB0, 0x1B42DA0),
    0x17742C4: (0x17742A0, 0x1B42DA0),
    0x177493B: (0x1774900, 0x1B42DA0),
    0x1774959: (0x1774900, 0x1B42DA0),
    0x17749A2: (0x1774900, 0x1B42DA0),
    0x17749E8: (0x1774900, 0x1B42DA0),
    0x1774A1F: (0x1774900, 0x1B42DA0),
    0x1774AA8: (0x1774900, 0x1B42DA0),
    0x177707E: (0x1776FB0, 0x1B42DA0),
    0x1786D7F: (0x1786A80, 0x1B42DA0),
    0x179284B: (0x1792770, 0x1B42DA0),
    0x17985FE: (0x17985C0, 0x1B42DA0),
    0x2038029: (0x2037B50, 0x1B42DA0),
    0x203814C: (0x2037B50, 0x1B42DA0),
    0x2039FB0: (0x20397F0, 0x1B42DA0),
    0x203A774: (0x20397F0, 0x1B42DA0),
    0x2045EBE: (0x2045E10, 0x1B42DA0),
    0x2BD9E4: (0x2BCF50, 0x1B42DA0),
    0xAD9BF3: (0xAD9BC0, 0x1B42DA0),
    0x12FDEC8: (0x12FDE30, 0x1B42DA0),
    0x1750DDC: (0x1750D60, 0x1B42DA0),
    0x1750E03: (0x1750D60, 0x1B42DA0),
    0x175151C: (0x17514D0, 0x1B42DA0),
    0x17515A4: (0x17514D0, 0x1B42DA0),
    0x1F79DC3: (0x1F79CD0, 0x1B42DA0),
    0x203C7A1: (0x203C780, 0x1B42DA0),
    0x204D4EB: (0x204D4A0, 0x1B42DA0),
    0x2080A91: (0x2080810, 0x1B42DA0),
    0x210E91E: (0x210E8C0, 0x1B42DA0),
    0x211FEE6: (0x211F780, 0x1B42DA0),
    0x213CAF2: (0x213CA40, 0x1B42DA0),
    0x2C30DD: (0x2C3030, 0x1B42010),
    0x1216594: (0x1216580, 0x1B42010),
    0x2BD642: (0x2BCF50, 0x1B42DA0),
    0xB42346: (0xB41F90, 0x19A5610),
    0xB4272D: (0xB41F90, 0x19A5610),
    0x1774B0B: (0x1774900, 0x19A5610),
    0x2035611: (0x2035020, 0x19A5610),
    0x20380DE: (0x2037B50, 0x19A5610),
    0x210411C: (0x2104030, 0x1B42DA0),
    0x21041A5: (0x2104030, 0x19A5610),
    0x20E5D9A: (0x20E5D50, 0x1B42DA0),
    0x20FE83A: (0x20FE7F0, 0x1B42DA0),
    0x2042E26: (0x2042140, 0x1B42DA0),
    0x2042E32: (0x2042140, 0x19A5610),
    0x4A875B: (0x4A8750, 0x1B42010),
    0x1AC39C0: (0x1AC39B0, 0x1B42010),
    0x2037D81: (0x2037B50, 0x1B42DA0),
    0x2038282: (0x2037B50, 0x1B42DA0),
    0x20355D7: (0x2035020, 0x1B42DA0),
    0x118E3BB: (0x118E350, 0x1B42DA0),
    0x20380B9: (0x2037B50, 0x1B42DA0),
    0x128ED8C: (0x128E7F0, 0x1B42DA0),
    0x11A6D1C: (0x11A6AA0, 0x1B42DA0),
    0x2047FF4: (0x2047A70, 0x19A5610),
    0x2034DED: (0x2034C40, 0x19A5610),
    0x2038341: (0x2038330, 0x19A5610),
    0x2037AFF: (0x2037AC0, 0x19A5610),
    0x1D9EE28: (0x1D9EBB0, 0x19A5610),
    0x1E249B2: (0x1E24940, 0x19A5610),
    0x172E760: (0x172E680, 0x1B465B0),
    0x176A112: (0x1769FB0, 0x1F9D6F0),
    0x210415D: (0x2104030, 0xAEDB00),
    0x1B19A48: (0x1B19A30, 0x19A5610),
    0x1B19B58: (0x1B19B40, 0x19A5610),
    0x1B19C78: (0x1B19C60, 0x19A5610),
    0x1B19D25: (0x1B19D00, 0x19A5610),
    0x1B19DC5: (0x1B19DA0, 0x19A5610),
    0x1B6DE50: (0x1B6DCA0, 0x1B42010),
    0x1B70556: (0x1B703D0, 0x1B42010),
    0x1B70A44: (0x1B70670, 0x1B42010),
    0x1B718C4: (0x1B71570, 0x1B42010),
    0x1B61187: (0x1B602B0, 0x1B42010),
    0x21181C2: (0x2118170, 0x1B42DA0),
    0x11B2F5C: (0x11B2DD0, 0x1B42DA0),
    0x125A1E0: (0x1259D60, 0x1B42DA0),
    0x17550D0: (0x1754EA0, 0x119BF50),
    0x1754D05: (0x17549E0, 0x119BF50),
    0x125A53B: (0x1259D60, 0x1B42DA0),
    0x125A239: (0x1259D60, 0x1B42DA0),
    0x1F778F0: (0x1F776D0, 0x1B42DA0),
    0x18908EB: (0x18907D0, 0x1B42DA0),
    0x173CFDA: (0x173CFA0, 0x1B42DA0),
    0x173CF14: (0x173CF00, 0x1B42DA0),
    0x121EE4C: (0x121ECC0, 0x1B42DA0),
    0x12190DB: (0x1217E50, 0x1B42DA0),
    0x1E2B6A7: (0x1E2B660, 0x1B42010),
    0x0286289: (0x0286270, 0x1B42010),
    0x0283C64: (0x0283C50, 0x1B42010),
    0x1B3CEDA: (0x1B3CE90, 0x1B42010),
    0x1CB938A: (0x1CB92D0, 0x1B42010),
    0x1CB4388: (0x1CB4370, 0x1B42010),
    0x1B3CEE7: (0x1B3CE90, 0x19A5610),
    0x0286294: (0x0286270, 0x19A5610),
    0x0283C7D: (0x0283C50, 0x19A5610),
    0x1BC2CC0: (0x1BC2A90, 0x19A5610),
    0x204303D: (0x2042140, 0x19A5610),
    0x1E2B6B2: (0x1E2B660, 0x19A5610),
    0x1CB9397: (0x1CB92D0, 0x19A5610),
    0x1CB4395: (0x1CB4370, 0x19A5610),
    0x1AEA217: (0x1AEA0F0, 0x19A5610),
    0x17550B3: (0x1754EA0, 0x19A5610),
    0x1754CF0: (0x17549E0, 0x19A5610),
    0x204305D: (0x2042140, 0x12F98F0),
    0x119BFDC: (0x119BF50, 0x0303BD0),
    0x203962D: (0x2039600, 0x0303BD0),
    0x172EDBE: (0x172ED80, 0x1B42DA0),
    0x102BFB5: (0x102BF80, 0x1B42DA0),
    0x1CF3A7D: (0x1CF37E0, 0x1CEC550),
    0x1CF3AA0: (0x1CF37E0, 0x1CF3E00),
    0x1C88BD6: (0x1C88B70, 0x0AFE790),
    0x1CC833D: (0x1CC80F0, 0x0AFE790),
    0x0AFE7EB: (0x0AFE790, 0x12E25E0),
    0x1CF390A: (0x1CF37E0, 0x12E25E0),
    0x1CF3257: (0x1CF31C0, 0x12E2590),
    0x189896B: (0x18988B0, 0x2174E30),
    0x1A8D6AE: (0x1A8D670, 0x19A5610),
    0x1A8D6A1: (0x1A8D670, 0x1B42010),
    0x1A8D64D: (0x1A8D630, 0x19A5610),
    0x1A8D640: (0x1A8D630, 0x1B42010),
    0x1A8D518: (0x1A8D500, 0x19A5610),
    0x1A8D50B: (0x1A8D500, 0x1B42010),
    0x1A8D3F5: (0x1A8D3C0, 0x19A5610),
    0x1A8D3DF: (0x1A8D3C0, 0x1B42010),
    0x1A8D398: (0x1A8D380, 0x19A5610),
    0x1A8D38B: (0x1A8D380, 0x1B42010),
    0x1A8D358: (0x1A8D340, 0x19A5610),
    0x1A8D34B: (0x1A8D340, 0x1B42010),
    0x1A8CE38: (0x1A8CE20, 0x19A5610),
    0x1A8CE2B: (0x1A8CE20, 0x1B42010),
    0x1A8CBC0: (0x1A8CB40, 0x19A5610),
    0x1A8CBB3: (0x1A8CB40, 0x1B42010),
    0x175467B: (0x17545D0, 0x19A5610),
    0x119C040: (0x119C030, 0x1A8D330),
    0x1754693: (0x17545D0, 0x11A0720),
    0x175B46E: (0x175B1C0, 0x2738590),
    0x175B354: (0x175B1C0, 0x1B42DA0),
    0x173966A: (0x1739400, 0x1B42DA0),
    0x20417B1: (0x2041700, 0x1B42DA0),
    0x1F5A76B: (0x1F5A410, 0x1B42DA0),
    0x0EEF8A4: (0x0EEF870, 0x1B42DA0),
    0x0EEF624: (0x0EEF570, 0x1B42DA0),
    0x0EED078: (0x0EECF90, 0x1AE5300),
    0x0EED3A2: (0x0EED340, 0x1B42DA0),
    0x0EED382: (0x0EED340, 0x1B42DA0),
    0x0EED02D: (0x0EECF90, 0x1B42DA0),
    0x12F8263: (0x12F8150, 0x1B42DA0),
    0x1BF2C9F: (0x1BF2C70, 0x1BF2110),
    0x125AB1E: (0x125AA00, 0x1B42DA0),
    0x1A4341A: (0x1A42F50, 0x0CE47F0),
    0x1D0512D: (0x1D05000, 0x1AE5300),
    0x1D050CE: (0x1D05000, 0x1B42DA0),
    0x1A43354: (0x1A42F50, 0x19A5610),
    0x1F5A84A: (0x1F5A7C0, 0x19A5610),
    0x17A8994: (0x17A8040, 0x1B42DA0),
    0x1CC6AA5: (0x1CC6980, 0x1B0E2B0),
    0x1CC6A49: (0x1CC6980, 0x1B0E2B0),
    0x1B3767E: (0x1B37640, 0x1B32E40),
    0x1B376A9: (0x1B37640, 0x1B32E40),
    0x1742952: (0x17428C0, 0x1B977A0),
    0x11A148A: (0x11A11C0, 0x1B81DA0),
    0x1768685: (0x17685C0, 0x1AB2D60),
    0x17AB30B: (0x17AB220, 0x1B81DA0),
    0x17639A2: (0x1763950, 0x1B1A650),
    0x2042D4B: (0x2042140, 0x19A5610),
    0x11A27B2: (0x11A2660, 0x1F75920),
    0x20456D2: (0x2045350, 0x1AC18B0),
    0x1193ACC: (0x11939D0, 0x1B81DA0),
    0x1AC4582: (0x1AC42F0, 0x28A2A0),
    0x11A9B4B: (0x11A9AB0, 0x1B39640),
    0x11A9B57: (0x11A9AB0, 0x1B39770),
    0x11A2CE6: (0x11A2860, 0x1B1A650),
    0x1AE55C2: (0x1AE5300, 0x24B980),
    0x11A9B75: (0x11A9AB0, 0x1B41F30),
    0x1B97737: (0x1B976F0, 0x2300900),
    0x1B9776B: (0x1B976F0, 0x2300420),
    0x118E3DB: (0x118E350, 0x1230BB0),
    0x1A8A919: (0x1A8A7F0, 0xFCC460),
    0x1A8A933: (0x1A8A7F0, 0xFCC650),
    0x119F9FA: (0x119F9D0, 0x19A7570),
    0x1BB4A08: (0x1BB4870, 0x1B0E2B0),
    0x1B43825: (0x1B42FD0, 0x1B485B0),
    0x11A6AB2: (0x11A6AA0, 0x11A6D50),
    0x11A6CDF: (0x11A6AA0, 0x129FBE0),
    0x0585BA9: (0x0585AF0, 0x04C62A0),
}

# (world entry, getter call, payload vft reference), keyed by outgoing vcall.
QUEST_EXIT_SITES = {
    0x1B6DE82: (0x1B6DCA0, 0x1B6DE50, 0x1B6DE5D),
    0x1B70587: (0x1B703D0, 0x1B70556, 0x1B70563),
    0x1B70A71: (0x1B70670, 0x1B70A44, 0x1B70A51),
    0x1B718F5: (0x1B71570, 0x1B718C4, 0x1B718D1),
    0x1B611B4: (0x1B602B0, 0x1B61187, 0x1B61194),
}

M3_REMOVED_GUARDS = {
    0x19A5610: {
        0x0B4234B: "48 8B D8 48 85 C0 74 2A",
        0x0B42732: "48 8B D8 48 85 C0 74 2A",
        0x0EF6D9D: "48 85 C0 74 11",
        0x10A923D: "48 85 C0 0F 84 5F 01 00 00",
        0x10B299C: "48 8B D0 48 85 C0 74 36",
        0x10BE544: "48 85 C0 74 0B",
        0x11DFB04: "48 85 C0 74 63",
        0x1734521: "48 85 C0 74 08",
        0x1734948: "48 85 C0 74 27",
        0x1734B70: "48 85 C0 74 17",
        0x1734E2C: "48 85 C0 74 08",
        0x1734FB7: "48 85 C0 74 1B",
        0x173512F: "48 85 C0 74 08",
        0x173D9EA: "48 85 C0 74 3B",
        0x1742960: "48 85 C0 74 1A",
        0x17467F0: "48 85 C0 74 08",
        0x174817D: "48 85 C0 74 17",
        0x1774B10: "48 85 C0 74 15",
        0x1783C28: "48 85 C0 74 0B",
        0x1784FA1: "48 8B F8 48 85 C0 74 21",
        0x1786D51: "48 85 C0 74 0D",
        0x1786DFA: "48 8B F0 48 85 C0 74 3E",
        0x1792B18: "48 85 C0 74 08",
        0x17971B5: "48 85 C0 74 12",
        0x17A3AA0: "48 85 C0 74 0A",
        0x17A3EF1: "48 85 C0 74 0A",
        0x17AAD7C: "48 85 C0 74 0D",
        0x17AB2DE: "48 8B 7C 24 50 48 85 C0",
        0x1A52B81: "48 85 C0 74 0C",
        0x1A52C51: "48 85 C0 74 0C",
        0x1ADEDE5: "48 85 C0 74 09",
        0x1ADFC6A: "48 8B D8 48 85 C0 74 51",
        0x1AE9BC2: "48 8B F0 48 85 C0 74 13",
        0x1AEA2E9: "48 8B D8 48 85 C0 0F 84 EB 02 00 00",
        0x1AEA333: "48 85 C0 0F 84 A4 02 00 00",
        0x1CBE81B: "48 85 C0 74 0C",
        0x1D5C912: "48 8B F0 48 85 C0 0F 84 15 02 00 00",
        0x1D5CABF: "48 85 C0 74 6F",
        0x1D8DDC4: "48 85 C0 74 6F",
        0x1D8E9ED: "48 85 C0 74 13",
        0x1D8EC70: "48 85 C0 74 0C",
        0x1D9EE2D: "48 85 C0 74 20",
        0x1E249B7: "8B DF 4C 8B F8 39 5E 48",
        0x1E27166: "48 85 C0 0F 84 27 01 00 00",
        0x1E3B415: "48 85 C0 74 13",
        0x1E508B1: "48 85 C0 74 10",
        0x1E55D8D: "48 85 C0 0F 84 7D 02 00 00",
        0x1E5DD69: "48 85 C0 0F 84 8D 00 00 00",
        0x1E5DE7F: "48 85 C0 74 6A",
        0x1E5EA76: "48 8B F8 48 85 C0 0F 84 85 00 00 00",
        0x1E5EB4E: "48 8B E8 48 85 C0 0F 84 44 02 00 00",
        0x1E5F7EE: "48 8B F0 48 85 C0 74 4E",
        0x1ECF59A: "48 85 C0 74 0D",
        0x1FB1CA0: "48 8B D8 48 85 C0 0F 84 13 01 00 00",
        0x2034DF2: "48 85 C0 74 1C",
        0x2035616: "48 8B D8 48 85 C0 74 2D",
        0x2037B04: "48 85 C0 74 0C",
        0x20380E3: "48 8B D8 48 85 C0 74 2D",
        0x2038346: "48 85 C0 74 12",
        0x2039AEE: "48 85 C0 74 08",
        0x203EAEB: "4C 8B F8 40 84 FF 0F 84 9E 02 00 00",
        0x203F69E: "48 85 C0 74 0A",
        0x2041C69: "48 85 C0 74 0C",
        0x2041EBD: "48 85 C0 74 0F",
        0x2042D50: "48 8B F8 48 85 C0 0F 84 8F 14 00 00",
        0x2042E37: "48 8B D8 48 85 C0 74 30",
        0x2044180: "4C 8B E8 48 85 C0 74 63",
        0x204422F: "48 85 C0 74 B7",
        0x2047FF9: "48 85 C0 74 0D",
        0x2103F28: "48 85 C0 74 34",
        0x21041AA: "48 85 C0 74 34",
        0x2127FAC: "48 85 C0 74 1D",
    },
    0x1B42DA0: {
        0x118E3C0: "84 C0 75 13",
        0x118E9C2: "84 C0 74 5C",
        0x11A6D21: "84 C0 75 0D",
        0x12597CA: "84 C0 74 74",
        0x1259899: "84 C0 0F 84 5D 03 00 00",
        0x125A050: "84 C0 74 D9",
        0x125A507: "84 C0 0F 84 1E FB FF FF",
        0x125A540: "84 C0 0F 84 E5 FA FF FF",
        0x128ED91: "84 C0 75 0D",
        0x12FDECD: "84 C0 74 19",
        0x172C3A8: "84 C0 74 0C",
        0x172EDC3: "84 C0 0F 84 8C 00 00 00",
        0x1740BD8: "84 C0 0F 84 A3 02 00 00",
        0x1742947: "84 C0 74 34",
        0x17543C8: "84 C0 74 7B",
        0x176397C: "84 C0 74 27",
        0x1768636: "84 C0 74 1B",
        0x1768665: "84 C0 74 3B",
        0x1783C85: "84 C0 74 60",
        0x1786DE0: "84 C0 74 5C",
        0x17A3A93: "84 C0 74 18",
        0x17A3EE4: "84 C0 74 18",
        0x17A4979: "84 C0 74 13",
        0x17A63CE: "84 C0 74 13",
        0x17A6411: "84 C0 74 3F",
        0x17A6524: "84 C0 74 13",
        0x17A692C: "8B 4F 30 84 C0 0F 84 DD 00 00 00",
        0x17A7496: "84 C0 74 13",
        0x17A7586: "84 C0 74 13",
        0x17A7652: "84 C0 74 13",
        0x17A772C: "84 C0 74 13",
        0x17A7945: "84 C0 74 0E",
        0x17A7A6D: "84 C0 74 13",
        0x17A8062: "84 C0 74 13",
        0x17A8917: "84 C0 74 25",
        0x17AB239: "84 C0 0F 84 CF 00 00 00",
        0x17AB2C7: "84 C0 74 0A",
        0x1931E19: "84 C0 74 65",
        0x1935751: "84 C0 74 32",
        0x19390C9: "84 C0 74 29",
        0x1939119: "84 C0 74 24",
        0x19395F4: "84 C0 74 18",
        0x19A6031: "84 C0 74 74",
        0x1F759FE: "84 C0 0F 84 BF 0D 00 00",
        0x1F75E50: "84 C0 0F 84 6D 09 00 00",
        0x1F762A3: "84 C0 0F 84 1A 05 00 00",
        0x1F764CE: "84 C0 74 13",
        0x1F79DC8: "84 C0 74 31",
        0x2037D86: "84 C0 48 8B 05 C9 A1 FD 02",
        0x20380BE: "84 C0 75 19",
        0x2038287: "4C 8B 74 24 70 48 8B 74 24 78",
        0x203878A: "84 C0 74 0E",
        0x203A874: "84 C0 0F 84 FA 00 00 00",
        0x203C7A6: "33 DB 0F B6 E8 8D 7B 08",
        0x2042E2B: "84 C0 74 5C",
        0x204D4F0: "44 0F B6 C0 48 8B D7 48 8B CB",
    },
}

M3_OPERAND_LOADS = {
    0x1754475: (0x1754270, "rax", 0x51C4368),
    0x125A246: (0x1259D60, "rax", 0x500DF10),
    0x06130A2: (0x0613090, "rax", 0x51C4640),
    0x061312A: (0x0613120, "rax", 0x51C4640),
    0x172EDCB: (0x172ED80, "rax", 0x51C4640),
    0x1D247FE: (0x1D247F0, "rax", 0x51C4640),
    0x1D2482E: (0x1D24820, "rax", 0x51C4640),

    0x20417BA: (0x2041700, "rax", 0x500E940),
    0x204180A: (0x2041700, "rax", 0x500E940),
    0x173967A: (0x1739400, "rax", 0x51C5150),
    0x1D8DD67: (0x1D8DD10, "rcx", 0x500DED0),
    0x1D8EBD5: (0x1D8EA10, "rcx", 0x500DED0),
    0x1D8EC17: (0x1D8EA10, "rcx", 0x500DED0),
    0x17A6A8B: (0x17A6550, "rax", 0x500DED0),
    0x2038AB0: (0x20388D0, "rax", 0x500DED0),
    0x2038ADE: (0x20388D0, "rax", 0x500DED0),
    0x2038B1D: (0x20388D0, "rax", 0x500DED0),
    0x2038B3F: (0x20388D0, "rax", 0x500DED0),
    0x1FB1337: (0x1FB12D0, "rax", 0x500DED0),
    0x1FB1256: (0x1FB1250, "rax", 0x500DED0),
    0x1FB1C77: (0x1FB12D0, "rax", 0x51C4400),
    0x2037E3C: (0x2037B50, "rax", 0x500E940),
    0x1F7E7D0: (0x1F7E7A0, "rax", 0x51C4400),
    0x1F7E81C: (0x1F7E7A0, "rax", 0x51C4400),
    0x1F7E874: (0x1F7E7A0, "rax", 0x51C4400),
    0x1F7E83E: (0x1F7E7A0, "rax", 0x500E180),
    0x1F7E061: (0x1F7DF60, "rcx", 0x51C4400),
    0x1F7E61D: (0x1F7E1F0, "rax", 0x51C4400),
    0x1F7E5EA: (0x1F7E1F0, "rcx", 0x51C4400),
    0x12597CE: (0x1259750, "rax", 0x5013830),
    0x12598A1: (0x1259750, "rax", 0x5013830),
    0x12598AC: (0x1259750, "rax", 0x5013830),
    0x125A50F: (0x1259D60, "rax", 0x5013830),
    0x125A51A: (0x1259D60, "rax", 0x5013830),
    0x17A641F: (0x17A63B0, "rcx", 0x500DED0),
    0x17A693F: (0x17A6550, "rdx", 0x500DED0),
    0x17A69D8: (0x17A6550, "rcx", 0x500DED0),
    0x17A8925: (0x17A88E8, "rcx", 0x500DED0),
    0x17A8940: (0x17A88E8, "rdx", 0x500DED0),
    0x585CB5: (0x585C20, "rcx", 0x500DED0),
    0x11A2CB2: (0x11A2860, "rax", 0x500DED0),
    0x11A42DD: (0x11A2860, "rcx", 0x51C4368),
    0x11A4336: (0x11A2860, "rcx", 0x51C4368),
    0x203878E: (0x2038770, "rax", 0x51C4368),
    0x203A87C: (0x20397F0, "rcx", 0x51C4368),
    0x203A95F: (0x20397F0, "rax", 0x51C4368),
    0x585B51: (0x585AF0, "rax", 0x51C4368),
    0x585C5B: (0x585C20, "rax", 0x500E180),
    0x585B34: (0x585AF0, "rax", 0x500E180),
    0x585B45: (0x585AF0, "rcx", 0x500EA70),
    0x129F848: (0x129F800, "rax", 0x51C4400),
    0x129F879: (0x129F800, "rax", 0x51C4400),
}

# The disassembly index omits the notification lambda and chained player fragments.
M3_PE_ONLY_WINDOWS = {
    0x1259850: (0x1259850, 0x12598FF),
    0x17550D0: (0x17550CD, 0x175511C),
    0x17550B3: (0x1754FC0, 0x17550CD),
    0x173CFDA: (0x173CFCA, 0x173D02C),
    0x17550B3: (0x1754FC0, 0x17550CD),
    0x173CFDA: (0x173CFCA, 0x173D02C),
    0x12F8263: (0x12F820E, 0x12F82AB),
    0x10232A9: (0x10231F0, 0x1023332),
    0x0EF7232: (0x0EF6FB0, 0x0EF7249),
    0x10236CE: (0x10236C0, 0x10236DB),
    0x17A8994: (0x17A88E8, 0x17A8A9A),
    0x572C40: (0x572C40, 0x573263),
    0x11A2660: (0x11A2660, 0x11A2688),
    0x11A27B2: (0x11A26C6, 0x11A27D8),
    0x12598A1: (0x1259850, 0x12598FF),
    0x12598AC: (0x1259850, 0x12598FF),
    0x1F7E1F0: (0x1F7E1F0, 0x1F7E239),
    0x1F7E5EA: (0x1F7E5E4, 0x1F7E683),
    0x1F7E61D: (0x1F7E5E4, 0x1F7E683),
    0x203878E: (0x2038770, 0x20387A1),
    0x17A8925: (0x17A88E8, 0x17A8A9A),
    0x17A8940: (0x17A88E8, 0x17A8A9A),
    0x1D94D30: (0x1D94D30, 0x1D94D94),
}

RENDER_OUTPUT_SITES = {
    0x1196CAE: (0x1196A80, "F3 0F 10 88 44 02 00 00 F3 0F 11 44 24 20 F3 0F 10 80 48 02 00 00 80 B9 CD 57 00 00 00"),
    0x1196CFF: (0x1196A80, "80 B9 25 56 00 00 00 F3 0F 10 80 40 02 00 00 F3 0F 10 88 44 02 00 00 F3 0F 10 90 48 02 00 00 75 22 F3 0F 11 81 10 56 00 00 F3 0F 11 89 14 56 00 00 F3 0F 11 91 18 56 00 00 C7 81 1C 56 00 00 00 00 00 00"),
    0x12ACAAE: (0x12ABAC0, "F3 0F 11 98 44 E9 00 00"),
    0x12ACABD: (0x12ABAC0, "F3 0F 10 45 CF F3 0F 11 80 40 E9 00 00"),
    0x12ACAD1: (0x12ABAC0, "F3 0F 10 4D DB F3 0F 11 88 4C E9 00 00"),
    0x12ACAE5: (0x12ABAC0, "F3 0F 10 45 D7 F3 0F 11 80 48 E9 00 00"),
    0x1FB1DDC: (0x1FB12D0, "C7 80 44 E9 00 00 00 00 80 3F"),
    0x1FB1DED: (0x1FB12D0, "C7 80 40 E9 00 00 0A D7 23 3C"),
    0x1FB1DFE: (0x1FB12D0, "C7 80 4C E9 00 00 00 00 80 3F"),
    0x1FB1E0F: (0x1FB12D0, "C7 80 48 E9 00 00 00 00 80 3F"),
}

# Unwind extents for object callbacks in catalog gaps and chained parents.
M4B_PE_WINDOWS = {
    0x2124B20: (0x2124B20, 0x2124B88),
    0x20E5FA0: (0x20E5FA0, 0x20E5FCE),
    0x20ED6B0: (0x20ED6B0, 0x20EE054),
    0x210F120: (0x210EFAB, 0x210F1D9),
    0x210F134: (0x210EFAB, 0x210F1D9),
    0x0AD9BF3: (0x0AD9BC0, 0x0AD9C07),
    0x211FEE6: (0x211FEB9, 0x2120062),
    0x213CAF2: (0x213CABF, 0x213CC91),
    0x20E5D9A: (0x20E5D50, 0x20E5E8D),
    0x20FE83A: (0x20FE7F0, 0x20FE92D),
    0x1B61187: (0x1B60433, 0x1B62074),
    0x20801D0: (0x20801D0, 0x2080306),
    0x1EE7AB0: (0x1EE7AB0, 0x1EE7FC3),
}

M4B_VTABLE_SLOTS = (
    (0x34D2C88, 0xA0, 0x211CBF0), (0x34D3070, 0xA0, 0x211E8A0),
    (0x34D3478, 0xA0, 0x2120A70), (0x34D38B8, 0xA0, 0x2124B20),
    (0x34D3C80, 0xA0, 0x2127100), (0x34D4048, 0xA0, 0x210FD60),
    (0x34D4410, 0xA0, 0x212B780), (0x34D48E0, 0xA0, 0x210FD60),
    (0x34D4CA8, 0xA0, 0x21325C0), (0x34D5090, 0xA0, 0x2134C00),
    (0x34D5480, 0xA0, 0x2137440), (0x34D6368, 0xA0, 0x210FD60),
    (0x34D6760, 0xA0, 0x214EB80), (0x34D6760, 0x228, 0x2146720),
    (0x34D6C88, 0xA0, 0x214EB80), (0x34D6C88, 0x228, 0x21487F0),
    (0x34CA0E0, 0xA0, 0x20E5FA0), (0x34CA0E0, 0x158, 0x20E5A80),
    (0x34CEEA0, 0xA0, 0x20FE930), (0x34CEEA0, 0x158, 0x20FE4B0),
    (0x34CB450, 0xA0, 0x20ED6B0), (0x34CB450, 0x218, 0x20EFAB0),
    (0x34CB450, 0x250, 0x20EB3C0), (0x34CBCC8, 0xA0, 0x20F32B0),
    (0x34D00C8, 0xA0, 0x2104030), (0x34D00C8, 0x160, 0x2103EF0),
    (0x34ADA70, 0xA0, 0x20862B0),
    (0x34B2070, 0xA0, 0x2097310), (0x34B2530, 0xA0, 0x2097310),
    (0x34B2790, 0xA0, 0x2097690), (0x34B29C0, 0xA0, 0x20977A0),
    (0x34B2BF8, 0xA0, 0x2097310), (0x34B4010, 0xA0, 0x2099560),
    (0x30AE6C8, 0x50, 0x1FBD010), (0x30AE6C8, 0x58, 0x1FBD220),
    (0x30AE6C8, 0x228, 0x0AD9BC0), (0x30AE6C8, 0xA0, 0x0ADA030),
    (0x34D5E90, 0x228, 0x213CA40), (0x34D5E90, 0xA0, 0x213FDF0),
    (0x34AD298, 0x50, 0x20801D0), (0x34AD298, 0x58, 0x2083220),
    (0x34AD298, 0xA0, 0x2080810),
    (0x34CA340, 0x00, 0x20E5170), (0x34CA340, 0x10, 0x20E51B0),
    (0x34CF130, 0x00, 0x20FD810), (0x34CF130, 0x10, 0x20E51B0),
)

# A single rel32 operand in the copied prologue and its original destination.
RELOCATED_PROLOGUES = {
    0x2143E90: (13, 0x2116310),
    0x1F60560: (4, 0x1F605EF),
    0x2146720: (14, 0x214DFA0),
    0x21487F0: (14, 0x214DFA0),
    0x20FE4B0: (10, 0x20F1150),
    0x20E5170: (3, 0x34CA340),
    0x20FD810: (3, 0x34CF130),
    0x1766200: (14, 0x0C1E990),
    0x1776FB0: (13, 0x5011F58),
    0x0283C50: (16, 0x500ECA0),
    0x12E22B0: (3, 0x324A188),
    0x1A8D630: (9, 0x500ECA0),
    0x1D34300: (12, 0x500DF70),
    0x1D34090: (12, 0x500DF70),
    0x0EED340: (14, 0x1F62730),
    0x175B1C0: (14, 0x335FF50),
    0x13E61D0: (15, 0x13E62A7),
    0x1D5C8E0: (16, 0x500ECA0),
    0x10AB870: (9, 0x321567C),
    0x10AD460: (13, 0x3215DA8),
    0x1E27140: (12, 0x500ECA0),
    0x1E447C0: (10, 0x1E46620),
    0x1AC3CC0: (3, 0x34D9D34),
    0x573530: (12, 0x500ECA0),
    0x1E5F7C0: (16, 0x500ECA0),
    0x2037AC0: (10, 0x1F5F340),
    0x1AC4DD0: (10, 0x2E4FE70),
    0x1B82E80: (15, 0x1B83168),
    0x1196A80: (10, 0x118D4E0),
    0x20388D0: (16, 0x500DE70),
    0x1BA5410: (14, 0x2227E00),
    0x1CC5790: (5, 0x1CC59AF),
}

M2_CALLER_RETURNS = [
    (0x2042355, 0x19A5610, "E8 BB 32 96 FF 4C 8B E0 48 85 C0 74 60"),
    (0x20425C7, 0x1B42DA0, "E8 D9 07 B0 FF 84 C0 0F 84 A2 00 00 00"),
    (0x2042E93, 0x19A5610, "E8 7D 27 96 FF 4C 8B E0 48 85 C0 0F 84 5C 01 00 00"),
    (0x16BF455, 0x19A5610, "E8 BB 61 2E 00 48 85 C0 0F 84 D0 06 00 00"),
    (0x1747817, 0x19A5610, "E8 F9 DD 25 00 48 85 C0 74 20"),
    (0x212E4B6, 0x19A5610, "E8 5A 71 87 FF 48 85 C0 74 0E"),
    (0x1754CF5, 0x19A5610, "E8 1B 09 25 00 48 8B B4 24 90 00 00 00 48 85 C0"),
    (0x17550B8, 0x19A5610, "E8 58 05 25 00 4C 8B B4 24 60 01 00 00"),
    (0x1F59E30, 0x19A5610, "E8 E0 B7 A4 FF 48 8B D8 48 85 C0 74 20"),
]

# Native producer, receiver, support and presentation edges retained by M2.
M2_NATIVE_CALLS = [
    (0x1BB7CF9, 0x1BA58C0), (0x13974BC, 0x1BB4B60), (0x1BB2B76, 0x1BB4B60),
    (0x1BB4BF7, 0x2038F30), (0x1BB4D75, 0x2038F30), (0x1BB2B61, 0x1B42430),
    (0x1BB4C9C, 0x1B007F0), (0x1BB4CC1, 0x1681CC0), (0x1BB4CDC, 0x1680E40), (0x1BB4CE7, 0x1681E50),
    (0x204239D, 0x1B4EB90), (0x20423AC, 0x11A0490), (0x20425E1, 0x1B4D710), (0x2042FF6, 0x11A1110),
    (0x1CC5861, 0x1B42430), (0x1CC5920, 0x05DC320),
    (0x119A52C, 0x119F9D0), (0x119FB28, 0x1B39220),
    (0x11B36AD, 0x2039040), (0x11B36BD, 0x1F631C0), (0x11B36E6, 0x19A3290),
    (0x11B36F3, 0x19A3220), (0x11B377E, 0x1F75920), (0x11B3899, 0x1B4D8C0),
    (0x11960FC, 0x11C4680), (0x119620C, 0x0ADE350),
    (0x1B9709C, 0x1B99920), (0x1B99D92, 0x1B9B530),
]

M2_NATIVE_BYTES = {
    0x02683A0: "B8 16 00 00 00 C3",
    0x0A219B0: "B8 47 00 00 00 C3",
    0x1BB4B52: "E9 09 00 00 00",
    0x1BB4C7B: "89 BE 10 0B 00 00",
    0x1BB4DBA: "44 89 B6 10 0B 00 00",
    0x1BB7D3E: "41 FF 90 A0 00 00 00 C7 83 10 0B 00 00 00 00 00 00",
    0x04A7480: ("80 B9 C8 0B 02 00 00 74 06 B8 03 00 00 00 C3 8B 89 34 09 02 00 85 C9 74 10 "
                "33 C0 FF C9 83 F9 01 BA 02 00 00 00 0F 46 C2 C3 B8 01 00 00 00 C3"),
    0x1B99BA6: "81 BB D8 10 00 00 A6 F0 00 00",
    0x1B9A765: "89 83 D8 10 00 00",
    0x1B9A678: "17 A3 B9 01",
    0x1B9A6D6: "15",
    0x1B9B536: ("0F B7 81 62 10 00 00 48 8B D9 66 83 F8 01 7E 10 66 FF C8 66 89 81 62 10 00 00 "
                "48 83 C4 20 5B C3 0F B7 81 5C 10 00 00 66 89 81 62 10 00 00"),
    0x1B9B578: "FF 92 18 09 00 00 89 83 20 0E 00 00",
}

# Engine call targets from engine_1523.h.
CALL_TARGETS = [
    ("cHumStatusManager::getDisplayAtk", 0x11C0480),
    ("sMhNetwork::resolveSession", 0x1B0DEE0),
    ("cHumStatusManager::getDisplayElem", 0x11C05C0),
    ("cHumStatusManager::getDisplayAff", 0x11C0820),
    ("cHumStatusManager::getTotalDef", 0x11C0B40),
    ("Hunting Horn range check", 0x2128B40),
    ("Hunting Horn apply song", 0x0AEDCE0),
    ("Hunting Horn can show song toast", 0x0AEEAD0),
    ("Hunting Horn show song toast", 0x19A2DC0),
    ("Native pouch slot mutation", 0x1895930),
    ("Pouch camp HUD refresh", 0x1ADFF80),
    ("Native pickup quest credit", 0x1B74020),
    ("Native pickup full-pouch swap modal", 0x1894CA0),
    ("Guiding Lands final-carve lure grant", 0x134A110),
    ("cEquipWork constructor", 0x0B1B6F0),
    ("cUserData equipped box index", 0x1354930),
    ("cPlayerCreateInfo::fillExtras", 0x19A81E0),
    ("uPlayer::setInitialSpawnTransform", 0x2044EE0),
    ("Kinsect data by equipment ID", 0x197E690),
    ("Scope aim mouse wheel", 0x0488890),
    ("sOtomo companion flag query", 0x1B34540),
    ("Actor camera geometry output", 0x1F9D6F0),
    ("sPlayer siege area commit", 0x1B465B0),
    ("sMhGUI alternate transition request", 0x177F090),
    ("sMhGUI default transition request", 0x177EEE0),
    ("uMhGUI transition open", 0x1FB7CF0),
    ("Wide-range item result", 0x1A55880),
    ("Wide-range item prompt", 0x1A52450),
    ("Float shell recipient grant", 0x0AEDB00),
    ("Monster hit reaction transport", 0x1CC9450),
    ("cObjHitInfo::getHitSource", 0x12DBE50),
    ("Fishing capture actor operation", 0x119BF50),
    ("Player setup scene visual", 0x12F98F0),
    ("Capture display reset", 0x0303BD0),
    ("uGm000 deactivate", 0x1CEC550),
    ("uGm000 resource disable", 0x1CF3E00),
    ("Native carve commit", 0x0AFE790),
    ("cPopPickData::peek", 0x12E2590),
    ("Native pickup RNG step", 0x2174E30),
    ("cPopPickData entry availability", 0x12E25C0),
    ("cPopPickData::dequeue", 0x12E25E0),
    ("Sound quest ID", 0x1B57A10),
    ("Sound quest active predicate", 0x1B58A00),
    ("Action actor resolution", 0x1782090),
    ("sActBtnHud::update", 0x0CE47F0),
    ("sActBtn entry copy assignment", 0x1A42040),
    ("sMhGUI action hint", 0x1AE5300),
    ("actor BGM", 0x1B977A0),
    ("stage camera phase", 0x1AB2D60),
    ("sTime::rebuildEffects", 0x1B81DA0),
    ("CameraShakeConstruct", 0x289B70),
    ("CameraShakeDestroy", 0x289CD0),
    ("CameraShakeClear", 0x28A610),
    ("CameraShakeSelect", 0x28A2A0),
    ("FindCompanion", 0x1B32E40),
    ("CameraEventCompanion", 0x1B39640),
    ("CameraEventOtherCompanions", 0x1B39770),
    ("sFade::move", 0x1A8A7F0),
    ("CopyHudNotification", 0x24B980),
    ("ApplyHudOperation", 0x1AD5640),
    ("HudShowNotification", 0x1D94D30),
    ("CameraEventParticipant", 0x1B41F30),
    ("RespawnAudioEvent", 0x2300900),
    ("RespawnAudioTransition", 0x2300420),
    ("cFade::construct", 0xFCC180),
    ("cFade::destroy", 0xFCC210),
    ("cFade::configure", 0xFCC390),
    ("cFade::stop", 0xFCC460),
    ("cFade::advance", 0xFCC650),
    ("PlMaster::wideRange", 0x119F9D0),
    ("PlMaster::catEntrust skill", 0x11C4680),
    ("PlMaster::catEntrust effect", 0x0ADE350),
    ("uPlayer::healHp", 0x1F628C0),
    ("Skill::getDisplayName", 0x0ED17A0),
    ("UiMsg::getText", 0x18BBDB0),
    ("UiMsg::format256", 0x03052C0),
    ("uAiEm::consumeCombatState prework", 0x1BA58C0),
    ("uPlayer::getTargetedEmInfo", 0x2038F30),
    ("sPlayer::getLocalPlayerAt", 0x1B42430),
    ("uEnemy::monsterNotice predicate", 0x05DC320),
    ("uAiEm::broadcastCombatState send", 0x1B0E2B0),
    ("sMhNetwork::localMember", 0x1B007F0),
    ("cEmCombatManager::resetRemoteAggro", 0x1681CC0),
    ("cEmCombatManager::addAggro", 0x1680E40),
    ("sItem::getPouchType", 0x1897610),
    ("sMhPad::updateRepeat", 0x1B172F0),
    ("sMhPad::blendInput", 0x1B17080),
    ("sMhPad::updateBindings", 0x1B16B80),
    ("cPadInfo::copy", 0x18D7C40),
    ("cPadInfo::clear", 0x18D7B60),
    ("cUserData::~cUserData", 0x1347680),
    ("cUserData::ctor", 0x13447F0),
    ("extra quest monster data", 0x030F150),
    ("monster stat category", 0x139F7D0),
    ("cResource::addRef", 0x2216E40),
    ("cResource::release", 0x22174D0),
    ("PlMaster::updateAimFade", 0x11A6D50),
    ("cPlCameraController::isAimView", 0x129FBE0),
    ("StickShellListAdd", 0x0CE1EF0),
    ("uAnimal036::score", 0x1BF2110),
    ("cSystem::unlock", 0x0246100),
    ("cCameraInterp::setWpTable", 0x136EB90),
    ("cComponentManager::find", 0x2227D10),
    ("cpHealthManager::GetMaxHP", 0x1216920),
    ("uGUIHudItemWindow::refreshItems", 0x1E2E620),
    ("uGUIHudItemWindow::refreshAmmo", 0x1E2EE10),
    ("uGUIHudItemWindow::rebuildAmmoRows", 0x1E2CDE0),
    ("PlMaster::setBallistaAmmo", 0x1194740),
    ("sMhPad::isActionTrig", 0x1B16860),
    ("sMhKb::isActionTrig", 0x0485D40),
    ("sMhMouse::isActionTrig", 0x0489550),
    ("sPlayer::allocSlot", 0x1B454F0),
    ("sPlayer::GetAvailablePlayerIndex", 0x1B417C0),
    ("sPlayer::submitTickets", 0x1B485B0),
    ("sPlayer::ticketsReady", 0x1B42E40),
    ("sPlayer::getSlotCreateInfo", 0x1B42300),
    ("sPlayer::RegisterPlayer", 0x1B45930),
    ("sPlayer::removeSlot", 0x1B48C20),
    ("sPlayer::rebuildGlobalList", 0x1B48D60),
    ("sPlayer::SetPositionAndRotation", 0x1C03AA0),
    ("sQuest::statTail", 0x1B6DF30),
    ("uPlayer::Allocator::Alloc", 0x2032F20),
    ("uPlayer::ctor", 0x2031B40),
    ("uPlayer::writeBackCreateInfo", 0x2044960),
    ("uPlayer::postCreateSetup", 0x2041700),
    ("sMhUnit::addBottom", 0x2219070),
    ("sMhUnit::kill", 0x2219370),
    ("sMhRender::removeFilter", 0x2279650),
    ("PlMaster::alloc", 0x11933B0),
    ("PlMaster::ctor", 0x11927A0),
    ("PlMaster::setPlayer", 0x1189220),
    ("PlMaster::killSubCam", 0x1197130),
    ("PlBase::init", 0x11905A0),
    ("PlMaster::updateTimers", 0x1190B90),
    ("PlMaster::postCmd", 0x118E350),
    ("PlMaster::toggleSprint", 0x11A9920),
    ("PlMaster::updateSlingerAimFlags", 0x11A46A0),
    ("PlMaster::toggleAim", 0x11A9580),
    ("PlMaster::dashTurn", 0x11A8750),
    ("PlMaster::baseEndFrame", 0x118D4E0),
    ("cPlayerCommandController::update", 0x1230BB0),
    ("cPlayerCommandController::queryMark", 0x122FD50),
    ("cPlayerCommandController::queryPeek", 0x122FD90),
    ("cPlayerCommandController::isBufferable", 0x1230100),
    ("cPlayerCommandController::set83", 0x12301F0),
    ("cPlayerCommandController::set87", 0x1230210),
    ("cActionController::doAction", 0x0269CE0),
    ("cTransitionCtrl::syncCurrent", 0x026BD00),
    ("uCharacterModel::getCurrentActionId", 0x1BFF740),
    ("uCharacterModel::getCurrentActionSet", 0x1BFF760),
    ("uPlayer::getMotionInput2", 0x1F620A0),
    ("uPlayer::getWeaponType", 0x1F627F0),
    ("uPlayer::getActionCat", 0x1F61F50),
    ("uPlayer::isDead", 0x1F631C0),
    ("uPlayer::setHp", 0x1F72AB0),
    ("uPlayer::isRiding", 0x2039040),
    ("sUserData::getSelectedSave", 0x1B8DBB0),
    ("sItem::getPouchCount", 0x1896DF0),
    ("rItemData::isInfiniteOrTool", 0x1897FE0),
    ("PlMaster::initMashGacha", 0x122E140),
    ("uPlayer::updateMaxHp", 0x1F79CD0),
    ("cWeaponGauge::update", 0x0AE7170),
    ("cSlingerAmmoHolder::updateCap", 0x1323CA0),
    ("mHumStatusManager::syncPrev", 0x11CB000),
    ("mHumStatusManager::tickProlonger", 0x11CB010),
    ("mHumStatusManager::clearAilments", 0x11BF3D0),
    ("mHumStatusManager::clearBlight", 0x11BFF80),
    ("mHumStatusManager::clearDebuff", 0x11BFD50),
    ("cpHmDamageCheck::reset", 0x12179F0),
    ("uWpBowgun::updateMagazine", 0x214E1E0),
    ("PlMaster::vftPreMove", 0x11A2860),
    ("PlMaster::vftPostMove", 0x119A390),
    ("PlMaster::vftEndFrame", 0x1196A80),
    ("PlMaster::vftOnActionStart", 0x11959A0),
    ("PlMaster::vftOnActionEnd", 0x1195F40),
    ("cpObjCollision::createNodeFromIndex", 0x12DE0F0),
    ("uHuman::isCrouchHurtbox", 0x1F5B000),
    ("uHuman::setSpecialFlag", 0x1F604B0),
    ("cSlingerAmmoHolder::setAmmo", 0x1322F20),
    ("cSlingerAmmoHolder::clearAmmo", 0x1323200),
    ("uEnemy::isDead", 0x1CB94F0),
    ("uEnemy::wasCreatedByMe", 0x1CBB480),
    ("PlMaster::getActiveMantle", 0x118F7D0),
    ("PlMaster::slingerPouchSync", 0x11A8980),
    ("uPlayer::isMounted", 0x1F5AE50),
    ("uPlayer::isStunned1", 0x1F5ADD0),
    ("uPlayer::isStunned2", 0x1F5AF10),
    ("uPlayer::isBoundOrMounted", 0x1F5ACB0),
    ("uPlayer::canAutoSheathe", 0x20394D0),
    ("uUnit::getCurrentActionFlags", 0x1BFF6F0),
    ("cmdCtrl::isAllowedA", 0x1230000),
    ("cpHmDamageCheck::reduceStun", 0x121C880),
    ("cUserData::getPouchSize", 0x1355A80),
    ("cUserData::getPouchSlot", 0x13558E0),
    ("cpStamina::getRuntimeMax", 0x0F246E0),
    ("PlMaster::transFilter", 0x1196260),
    ("cpStamina::getCap", 0x12FDAF0),
    ("cpStamina::resetHunger", 0x12FDDF0),
    ("cpStamina::setStamina", 0x12FDE10),
    ("cpStamina::setMaxStamina", 0x12FDE30),
    ("LifeRideManager::getRider", 0x1680200),
    ("LifeRideManager::attach", 0x16B2C40),
    ("uPlayer::canSprintCancel", 0x1782460),
    ("rItemData::getMaxStack", 0x18974D0),
    ("uPlayer::getSkillParamI32", 0x1922190),
    ("WideRange::checkArea", 0x19A3220),
    ("WideRange::checkFlag", 0x19A3290),
    ("getDefaultBaseHp", 0x19A57A0),
    ("getDefaultBaseStamina", 0x19A57B0),
    ("WideRange::getParam", 0x19A7570),
    ("sPlayer::markSlotReset", 0x1B40B40),
    ("sQuest::isPreservingStam", 0x1B59C70),
    ("uAiEm::hasInitParent", 0x1BA5480),
    ("uAiEm::getParent", 0x1BAD520),
    ("uAiEm::isLargeMonster", 0x1BAE4E0),
    ("uCharacterModel::setFlagBit", 0x1BFF450),
    ("Monster::getId", 0x1CB4FB0),
    ("uPlayer::loadSlingerMdl", 0x1F57EC0),
    ("uPlayer::hideSlingerArm", 0x1F5B8F0),
    ("uPlayer::showSlingerArm", 0x1F6F490),
    ("uPlayer::setBaseMaxHp", 0x1F72570),
    ("uPlayer::setHpRatio", 0x1F72AD0),
    ("uPlayer::resetWpSubState", 0x1F72E70),
    ("uPlayer::useHealingItem", 0x1F75920),
    ("uPlayer::getIndexInSession", 0x2038C30),
    ("uPlayer::refreshQuestMotion", 0x2039730),
    ("uPlayer::refreshAreaFlags", 0x2045E10),
    ("MtDefaultAllocator::get", 0x216F3F0),
    ("cUnitRef::assign", 0x2229160),
    ("cUnitRef::getMgr", 0x2229230),
    ("cActionController::getCurAction", 0x026A420),
    ("cActionController::getCurTime", 0x026A490),
    ("cEquipWork::computeSafiSetSkill", 0x0B1BF70),
    ("cPlKitchenEffect::getDefBonus", 0x0CD43F0),
    ("cPlKitchenEffect::getAtkBonus", 0x0CD4410),
    ("cPlKitchenEffect::getElemResBonus", 0x0CD4440),
    ("cPlKitchenEffect::getHpBonus", 0x0CD4460),
    ("cPlKitchenEffect::getStamBonus", 0x0CD4480),
    ("PlMaster::getMantleMaxTime", 0x118F7F0),
    ("nPl::cPlayerCreateInfo::copyFrom", 0x12576C0),
    ("cAimRay::setPrimary", 0x1320760),
    ("cAimRay::setSecondary", 0x1320780),
    ("cAimRay::setTargetHint", 0x13207A0),
    ("cAimRay::update", 0x1320960),
    ("cSlingerAmmoHolder::getKind", 0x13233F0),
    ("rLayeredArmor::getEntry", 0x1672160),
    ("cMantle::isPlus", 0x1672C20),
    ("uPlayer::isClawAim", 0x1782590),
    ("rItemMake::getEntry", 0x18973E0),
    ("rItemMake::getCount", 0x1897400),
    ("Bow::coatingIdxToItemId", 0x1980190),
    ("Bow::coatingItemIdToIdx", 0x19801F0),
    ("nPl::cPlayerCreateInfo::ctor", 0x199FA20),
    ("CmdCtrl::quantizeAngle", 0x19A0410),
    ("CmdCtrl::dequantizeAngle", 0x19A0450),
    ("sArea::sessionToCampSlot", 0x19A3730),
    ("sMhArea::getCampSpawn", 0x1AC0AF0),
    ("sPlayer::clearKitchenEffect", 0x1B415E0),
    ("sPlayer::getKitchenEffect", 0x1B41F50),
    ("sPlayer::applyKitchenEffect", 0x1B45350),
    ("uAiEm::getTarget", 0x1BAE000),
    ("uAiEm::isInCombat", 0x1BAE5D0),
    ("uEnemy::isConditionActive", 0x1CB9250),
    ("uCamp::isUnlocked", 0x1D18820),
    ("uPlayer::getBaseMaxHp", 0x1F62060),
    ("uPlayer::isRangedSlingerAim", 0x1F636E0),
    ("uPlayer::getAimMode", 0x2036020),
    ("uWeaponMain::getSharpnessLevel", 0x2117110),
    ("uWeaponMain::getSharpnessMax", 0x2117380),
    ("uWp11::isCoatingAllowed", 0x21441D0),
    ("uWpGun::hasSpecialAmmo", 0x214B8F0),
    ("uWpGun::isAmmoSupported", 0x214DF80),
    ("uWpGun::setSpecialAmmo", 0x214EC40),
    ("MtVec::toYawRad", 0x2178220),
    ("uModel::getMotion", 0x22361B0),
    ("cpPlSkillController::buildSkills", 0x12F82B0),
    ("SkillEquipSlot::ctor", 0x13A0120),
    ("uPlayer::buildSkillEquip", 0x19A7450),
    ("uCharacterModel::getCurrentAction", 0x1BFF720),
    ("uPlayer::getMotionInput", 0x1F62080),
    ("uPlayer::getAimTargetPos", 0x1F62510),
    ("sMhUnit::getGroup", 0x221A960),
    ("sMhUnit::newUnit", 0x0A7E980),
    ("cPlCameraController::getHubIdx", 0x129F7C0),
    ("cPlCameraController::move", 0x12A0530),
    ("cPlFilterEvtCtrl::move", 0x12BA6A0),
    ("cPlCameraController::init", 0x12A8A90),
    ("cCameraInterp::initRes", 0x136EBD0),
    ("cCameraInterp::update", 0x136ECF0),
    ("uPlayer::attachCamera", 0x1F725A0),
    ("uMhCamera::applyViewPreset", 0x1FA0FE0),
    ("sMhArea::getRespawnTransform", 0x1AC18B0),
    ("sWwiseBgmManager::onRespawn", 0x1B976F0),
    ("cPlFilterEvtCtrl::mark", 0x12B90C0),
    ("PlMaster::produceFilterEvents", 0x11A9AB0),
    ("cPlCameraEvent::update", 0x0585C20),
    ("PlMaster::endCameraEvent", 0x1195880),
    ("uEm::setCameraEventFlag", 0x04C62A0),
    ("cEmCombatTarget::hasGauge", 0x1681880),
    ("cEmCombatManager::checkDisengage", 0x1681930),
    ("cEmCombatTarget::checkReacquire", 0x16819F0),
    ("cEmCombatManager::clearAggro", 0x1681DD0),
    ("cEmCombatManager::rearm", 0x1681E50),
    ("cEmCombatManager::boostTimer", 0x1681E80),
    ("sMhNetwork::isOnlineSession", 0x1B02720),
    ("Render::isDx11", 0x24E9620),
    ("Render::isDx12", 0x24E9630),
    ("DrawCtx::beginSubScope", 0x23C3410),
    ("DrawCtx::endSubScope", 0x23CA730),
    ("cSurface::alloc", 0x25539F0),
    ("cDx12SwapChainSurface::ctor", 0x24E6C50),
    ("uMhGUI::draw", 0x1FB59F0),
    ("cGUI::draw", 0x2353030),
    ("cGUIObject::setHide", 0x2343310),
    ("cSceneViewContext::syncStageVolumetric", 0x255D770),
    ("cDx11SwapChainSurface::ctor", 0x25527B0),
    ("cSurface::release", 0x2554F90),
    ("cRenderTarget::alloc", 0x239BA30),
    ("cRenderTarget::ctor", 0x239B2B0),
    ("cSceneViewContext::alloc", 0x255C6B0),
    ("cSceneViewContext::ctor", 0x255BA70),
    ("cSceneViewContext::setScale", 0x255D700),
]

NON_CODE_RVA_PREFIXES = (
    "kRvaGlobal",
    "kRvaData",
    "kRvaVft",
    "kRvaDti",
    "kRvaFloat",
    "kRvaPtr",
)

M1_CALLER_RETURNS = [
    (0x0544272, 0x19A5610, bytes.fromhex("E8 9E 13 46 01 4C 8B F0 48 85 C0 0F 84 B7 03 00 00 48 8B 0D BB 03 C8 04")),
    (0x0EED032, 0x1B42DA0, bytes.fromhex("E8 6E 5D C5 00 84 C0 74 58 48 8B 05 7B 72 2D 04 8B 88 28 D3 00 00")),
    (0x0EF5B59, 0x1B42DA0, bytes.fromhex("E8 47 D2 C4 00 84 C0 74 47 48 8B 93 00 26 01 00 48 8B 0D 35 91 11 04")),
    (0x10AA28C, 0x19A5610, bytes.fromhex("E8 84 B3 8F 00 48 8B F0 E8 0C 01 3A FF 48 8B 0D B5 96 F6 03")),
    (0x1190D42, 0x1B42DA0, bytes.fromhex("E8 5E 20 9B 00 84 C0 74 0C 48 8B 0D E3 DF E7 03 E8 3E C7 9B 00")),
    (0x11B2B6C, 0x1B42DA0, bytes.fromhex("E8 34 02 99 00 84 C0 0F 84 93 00 00 00 48 8B 05 ED F3 E5 03")),
    (0x11B301A, 0x1B42DA0, bytes.fromhex("E8 86 FD 98 00 84 C0 74 23 49 8B 8F B0 0D 00 00 BA 80 00 00 00")),
    (0x125A27D, 0x1B42DA0, bytes.fromhex("E8 23 8B 8E 00 84 C0 0F 84 A8 FD FF FF 48 8B 0D C4 96 DB 03")),
    (0x12F8268, 0x1B42DA0, bytes.fromhex("E8 38 AB 84 00 84 C0 74 0E 48 8B 05 4D 5D D1 03 C6 80 B6 02 00 00 01")),
    (0x172DD03, 0x19A5610, bytes.fromhex("E8 0D 79 27 00 48 8B F8 48 85 C0 74 5F 4C 8B 0D 2E 69 A9 03")),
    (0x17429CE, 0x1B42DA0, bytes.fromhex("E8 D2 03 40 00 84 C0 74 3E 48 8B 0D 77 0F 8D 03 E8 D2 B1 44 00")),
    (0x17556FC, 0x19A5610, bytes.fromhex("E8 14 FF 24 00 48 85 C0 0F 84 4E 01 00 00 80 7B 3C 00 48 8B 4B 28")),
    (0x1755882, 0x19A5610, bytes.fromhex("E8 8E FD 24 00 48 85 C0 74 5A F3 44 0F 10 43 34 48 8B C8")),
    (0x175B359, 0x1B42DA0, bytes.fromhex("E8 47 7A 3E 00 84 C0 0F 84 12 01 00 00 48 8B 0D 50 93 A6 03")),
    (0x17637D9, 0x1B42DA0, bytes.fromhex("E8 C7 F5 3D 00 84 C0 74 7C 48 8B 0D 74 0D A6 03 45 33 C0")),
    (0x17685E4, 0x1B42DA0, bytes.fromhex("E8 BC A7 3D 00 84 C0 74 15 48 8B 0D 69 BF A5 03 45 33 C0")),
    (0x17A34B1, 0x1B42DA0, bytes.fromhex("E8 EF F8 39 00 84 C0 74 5F 40 38 B3 90 00 00 00 74 56 48 8B 0D 8B 04 87 03")),
    (0x18BC5A6, 0x19A5610, bytes.fromhex("E8 6A 90 0E 00 48 85 C0 74 0C 48 8B C8 E8 6D BA 8D FF 84 C0")),
    (0x19A61BB, 0x1B42DA0, bytes.fromhex("E8 E5 CB 19 00 84 C0 0F 84 CD 01 00 00 48 8B CB E8 75 D3 5B 00")),
    (0x1B28788, 0x19A5610, bytes.fromhex("E8 88 CE E7 FF 48 85 C0 74 23 B2 01 48 8B C8 E8 89 89 67 FF")),
    (0x1E2734B, 0x19A5610, bytes.fromhex("E8 C5 E2 B7 FF 48 85 C0 0F 84 09 03 00 00 48 8B C8 E8 04 10 37 FF")),
    (0x1E35A97, 0x19A5610, bytes.fromhex("E8 79 FB B6 FF 48 8B 0D A2 EB 38 03 48 8B E8 40 B7 01 E8 A7 A1 CA FF")),
    (0x204177B, 0x1B42DA0, bytes.fromhex("E8 25 16 B0 FF 84 C0 74 28 48 8B 05 32 2B 18 03 80 B8 EF D2 00 00 00")),
    (0x20417B6, 0x1B42DA0, bytes.fromhex("E8 EA 15 B0 FF 84 C0 74 18 48 8B 05 7F D1 FC 02 33 C9 39 8F 1C 37 01 00")),
    (0x20423CC, 0x1B42DA0, bytes.fromhex("E8 D4 09 B0 FF 84 C0 74 30 48 8B 0D 59 C9 FC 02 8B 41 7C")),
    (0x2042680, 0x1B42DA0, bytes.fromhex("E8 20 07 B0 FF 84 C0 0F 84 63 1B 00 00 48 8B 0D A1 C6 FC 02")),
    (0x204700F, 0x1B42DA0, bytes.fromhex("E8 91 BD AF FF 48 8B 74 24 70 84 C0 74 2D")),
    (0x210E923, 0x1B42DA0, bytes.fromhex("E8 7D 44 A3 FF 44 0F B6 C0 48 8B D7 48 8B CB E8 AE C1 A0 FF")),
]

M1_NATIVE_CALLS = [
    (0x1B8B949, 0x13447F0),  # Construct one element of the real cUserData array.
    (0x1348994, 0x1347680),  # Destruct the object without invoking the allocator.
    (0x1B169BC, 0x18D7B60),
    (0x1B169C6, 0x18D7C40),
    (0x1B16994, 0x1B16B80),
    (0x1B16A06, 0x1B17080),
    (0x1B16A1D, 0x1B172F0),
    (0x1B4D582, 0x139F7D0),
    (0x1B4D5D9, 0x030F150),
    (0x1896ED8, 0x1897610),
    (0x1B8F0CF, 0x136BEF0),
]

M1_TRANSIENT_STORES = [
    (0x1B41750, bytes.fromhex("C6 81 05 B0 00 00 01 C3")),
    (0x1B48B10, bytes.fromhex("F3 0F 11 89 08 B0 00 00 C3")),
    (0x1B48B20, bytes.fromhex("F3 0F 11 89 0C B0 00 00 C3")),
    (0x1B436E5, bytes.fromhex("F3 0F 11 86 10 B0 00 00")),
    (0x119AE8D, bytes.fromhex("F3 0F 11 83 20 B0 00 00")),
    (0x119AF7F, bytes.fromhex("89 B0 20 B0 00 00")),
    (0x1B45BAD, bytes.fromhex("89 A9 20 B0 00 00")),
]

EXPECTED_RET_RVA_TARGETS = {
    "kRvaRetPlMasterPreMoveReqGesture": 0x20449D0,  # uPlayer::requestGesture
}

EXPECTED_DATA_REFERENCES = {
    "kRvaDataSceneModePriority": (0x1B1A8FB, None),
    "kRvaGlobalSFade": (0x1750E30, None),
    "kRvaDataCombatRemoteAggro": (0x1BB4CCE, None),
    "kRvaGlobalMonsterNoticeGate": (0x1CC5914, None),
    "kRvaVftMsgCombatState16": (0x1BB7D08, None),
    "kRvaVftMsgQuestExit47": (0x1B6DE5D, None),
    "kRvaDataKbPadActionMap": (0x0485CF9, None),
    "kRvaDataKbPadActionMapCount": (0x0485CEA, None),
    "kRvaDtiPlMaster": (0x11971D0, ("cHumanControllerPlMaster::DTI::Instance", "MtDTI_144f9f158")),
    "kRvaDtiUHumanClaw": (0x0AD9AC0, "uHumanClaw::DTI::Instance"),
    "kRvaDtiUWeaponMain": (0x2117030, ("uWeaponMain::DTI::Instance", "PTR_PTR_145031bb0")),
    "kRvaDtiUWp10Insect": (0x213BA00, "uWp10Insect::DTI::Instance"),
    "kRvaDtiUShellBase": (0x207E230, "uShellBase::DTI::Instance"),
    "kRvaDtiUGimmick": (0x1FC2DC, "uGimmick::DTI::Instance"),
    "kRvaDtiUGm013": (0x1FCE2C, "uGm013::DTI::Instance"),
    "kRvaDtiUGm013Null": (0x1FCEDC, "uGm013Null::DTI::Instance"),
    "kRvaDtiUGm030": (0x1009D50, "uGm030::DTI::Instance"),
    "kRvaDtiUGm902": (0x1D27FA0, "uGm902::DTI::Instance"),
    "kRvaGlobalCameraEventState": (0x585C5B, None),
    "kRvaGlobalWaitingAreaTransition": (0x585B45, None),
    "kRvaGlobalSMhRender": (0x585B51, None),
    "kRvaVftMsgFastTravel48": (0x2045600, None),
}



def parse_rva_constants(engine_text: str) -> dict[str, int]:
    res: dict[str, int] = {}
    for m in re.finditer(
        r"constexpr\s+std::uintptr_t\s+(kRva\w+)\s*=\s*0x([0-9A-Fa-f]+)U?;",
        engine_text,
    ):
        res[m.group(1)] = int(m.group(2), 16)
    return res


def parse_prologues_in_cpp(cpp_text: str) -> dict[str, bytes]:
    res: dict[str, bytes] = {}
    for m in re.finditer(
        r"constexpr\s+std::uint8_t\s+(kPrologue\w+)\[(\d+)\]\s*=\s*\{(.*?)\};",
        cpp_text,
        re.DOTALL,
    ):
        name, sz_s, body = m.group(1), int(m.group(2)), m.group(3)
        bs = bytes(int(tok, 16) for tok in re.findall(r"0x([0-9A-Fa-f]+)", body))
        if len(bs) != sz_s:
            raise ValueError(f"{name}: declared size {sz_s} != {len(bs)} bytes")
        res[name] = bs
    return res


def extract_function_body(cpp_text: str, signature_regex: str) -> str:
    m = re.search(signature_regex, cpp_text)
    if not m:
        return ""
    start = cpp_text.find("{", m.end() - 1)
    if start < 0:
        return ""
    depth = 0
    for idx in range(start, len(cpp_text)):
        ch = cpp_text[idx]
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                return cpp_text[start + 1 : idx]
    return ""


def extract_all_function_bodies(cpp_text: str, signature_regex: str) -> str:
    bodies: list[str] = []
    for m in re.finditer(signature_regex, cpp_text):
        start = cpp_text.find("{", m.end() - 1)
        if start < 0:
            continue
        depth = 0
        for idx in range(start, len(cpp_text)):
            ch = cpp_text[idx]
            if ch == "{":
                depth += 1
            elif ch == "}":
                depth -= 1
                if depth == 0:
                    bodies.append(cpp_text[start + 1 : idx])
                    break
    return "\n".join(bodies)


def parse_hook_installations(hooks_text: str) -> list[dict[str, str]]:
    body = extract_all_function_bodies(hooks_text, r"bool\s+Install\w*Hooks\s*\([^)]*\)\s*\{")
    installs: list[dict[str, str]] = []
    call_re = re.compile(
        r"Install(Trampoline|DirectReplace|RelativeCall|VirtualCall|ByteCompare|InstructionCall|PointerLoad|DrawDispatch)Hook\s*\((.*?)\)\s*;",
        re.DOTALL,
    )
    for m in call_re.finditer(body):
        kind = m.group(1)
        args = m.group(2)
        hk_m = re.search(r"\b(g_hk_\w+)\b", args)
        rva_m = re.search(r"(?:g_base|base)\s*\+\s*(kRvaHook\w+)\b", args)
        pro_m = re.search(r"\b(kPrologue\w+)\s*,\s*sizeof\s*\(\s*(kPrologue\w+)\s*\)", args)
        relocation = re.search(r",\s*(\d+)U\s*$", args)
        installs.append(
            {
                "rel32_offset": relocation.group(1) if relocation else "0",
                "kind": kind,
                "hk_var": hk_m.group(1) if hk_m else "",
                "rva_const": rva_m.group(1) if rva_m else "",
                "prologue_const": pro_m.group(1) if pro_m else "",
                "sizeof_const": pro_m.group(2) if pro_m else "",
            }
        )
    return installs


def parse_hook_removals(hooks_text: str) -> list[str]:
    body = extract_all_function_bodies(hooks_text, r"(?:void|bool)\s+Remove\w*Hooks\w*\s*\([^)]*\)\s*\{")
    return re.findall(r"RemoveHook\s*\(\s*(g_hk_\w+)\s*\)", body)


def verify_rel32(data: bytes, ret_rva: int, target_rva: int, opcode: int = 0xE8) -> tuple[bool, str]:
    call_rva = ret_rva - 5
    off = (IMAGE_BASE + call_rva) - TEXT_VA
    if not (0 <= off <= len(data) - 5) or data[off] != opcode:
        return False, f"ret_rva=0x{ret_rva:07X} is missing rel32 opcode 0x{opcode:02X}"
    rel32 = struct.unpack_from("<i", data, off + 1)[0]
    actual_target = (ret_rva + rel32) & 0xFFFFFFFF
    if actual_target != target_rva:
        return (
            False,
            f"ret_rva=0x{ret_rva:07X} calls 0x{actual_target:07X}, expected 0x{target_rva:07X}",
        )
    return True, ""


def verify_group_a_packet_paths(data: bytes) -> bool:
    # The deleted guards reach one of two controller-owned packet producers and the common dispatch sink.
    removed_guards = (0x1736A4E, 0x1757D6C, 0x20445DE, 0x21283D9)
    edges = [
        *((ret, 0x19A5610, 0xE8) for ret in removed_guards),
        (0x1736A81, 0x119FCE0, 0xE8), (0x1757D9F, 0x119FCE0, 0xE8),
        (0x119FD65, 0x1B0E290, 0xE8), (0x1B0E2AA, 0x1B0DF00, 0xE8),
        (0x20445F3, 0x119FD80, 0xE9), (0x119FDD3, 0x119FDE0, 0xE8),
        (0x21283EE, 0x11A0350, 0xE8), (0x11A03DD, 0x119FDE0, 0xE8),
        (0x119FE6A, 0x1B0E340, 0xE8), (0x1B0E419, 0x1B0DF00, 0xE8),
        (0x119FEDD, 0x1B0E490, 0xE8), (0x119FF1D, 0x1B0E490, 0xE8),
        (0x1B0E5EC, 0x1B0DF00, 0xE8), (0x119FF24, 0x1B0E2B0, 0xE8),
        (0x1B0E322, 0x1B0DF00, 0xE8), (0x1B0E337, 0x1B0DF00, 0xE8),
    ]
    for ret, target, opcode in edges:
        ok, error = verify_rel32(data, ret, target, opcode)
        if not ok:
            print(f"[FAIL] Group A packet paths: {error}")
            return False
    print(f"[PASS] Group A packet paths: 4 guards removed, {len(edges)} exact rel32 edges verified")
    return True


def verify_m1_caller_paths(data: bytes) -> bool:
    for ret, target, expected in M1_CALLER_RETURNS:
        off = ret - 5 - 0x1000
        matches, error = verify_rel32(data, ret, target)
        if not matches or data[off:off + len(expected)] != expected:
            print(f"[FAIL] M1 caller 0x{ret:07X}: E8 or continuation mismatch {error}")
            return False
    print(f"[PASS] M1 native caller windows: {len(M1_CALLER_RETURNS)} exact")
    return True


def verify_m2_paths(data: bytes, rvas: dict[str, int]) -> bool:
    def at(rva: int, size: int) -> bytes:
        start = rva - (TEXT_VA - IMAGE_BASE)
        return data[start:start + size]

    ok = True
    for ret, target, encoded in M2_CALLER_RETURNS:
        expected = bytes.fromhex(encoded)
        if (not verify_rel32(data, ret, target)[0] or at(ret - 5, len(expected)) != expected):
            print(f"[FAIL] M2 caller 0x{ret:07X}: E8 or continuation mismatch")
            ok = False

    for site, target in M2_NATIVE_CALLS:
        valid, detail = verify_rel32(data, site + 5, target)
        if not valid:
            print(f"[FAIL] M2 native call: {detail}")
            ok = False
    for site, encoded in M2_NATIVE_BYTES.items():
        expected = bytes.fromhex(encoded)
        if at(site, len(expected)) != expected:
            print(f"[FAIL] M2 native bytes at 0x{site:07X}")
            ok = False

    for _, getter, payload in QUEST_EXIT_SITES.values():
        if not verify_rel32(data, getter + 5, 0x1B42010)[0]:
            print(f"[FAIL] M2 quest-exit player lookup at 0x{getter:07X}")
            ok = False
        lea = at(payload, 7)
        if lea[:3] != b"\x48\x8D\x0D" or payload + 7 + struct.unpack_from("<i", lea, 3)[0] != rvas["kRvaVftMsgQuestExit47"]:
            print(f"[FAIL] M2 quest-exit vft reference at 0x{payload:07X}")
            ok = False
    if ok:
        print("[PASS] M2 native call edges, 5 quest-exit payloads, caller guards and Fatalis phase code")
    return ok


def verify_m3_native_edges(data: bytes) -> bool:
    calls = (
        (0x2038282, 0x1B42DA0), (0x20355D7, 0x1B42DA0), (0x2034DFA, 0x11938D0),
        (0x1AC39C0, 0x1B42010), (0x204593C, 0x11939D0), (0x2045927, 0x1B40B40),
        (0x2045974, 0x1FA6440), (0x2045980, 0x1AC39B0),
        (0x20382A2, 0x2045350), (0x20355E5, 0x2045350), (0x2034DED, 0x19A5610),
        (0x203895A, 0x1F611B0), (0x20402F2, 0x1F6F560), (0x1F700BA, 0x179F4B0),
        (0x2042D4B, 0x19A5610), (0x1747CD9, 0x11B6CB0),
        (0x0B42363, 0x11A0DD0), (0x0B42378, 0x11A0DD0),
        (0x0B4274A, 0x11A0DD0), (0x0B4275F, 0x11A0DD0), (0x1774B25, 0x11A0DD0),
        (0x203562E, 0x11A0DD0), (0x2035646, 0x11A0DD0),
        (0x12B7849, 0x2219070), (0x24C82DB, 0x226CB90),
        (0x119314B, 0x1B83340), (0x17AAE80, 0x1B83340),
        (0x1AE751D, 0x24B980), (0x1E503D0, 0x1E55660),
        (0x1D8F0D3, 0x1D8E9D0), (0x1AE5931, 0x1D8EE40), (0x1D8EEA3, 0x554600),
        (0x1D8DD6E, 0x1A8A790), (0x1D8EBDC, 0x1A8A790), (0x1D8EC1E, 0x1A8A790),
        (0x11A2BB2, 0x1B44DA0), (0x11A2EB8, 0x1190AE0), (0x11A2ED0, 0x11A46A0),
        (0x1B39A21, 0x1B007F0),
    )
    valid = True
    for target, guards in M3_REMOVED_GUARDS.items():
        for ret, encoded in guards.items():
            expected = bytes.fromhex(encoded)
            offset = ret - 0x1000
            if (not verify_rel32(data, ret, target)[0] or
                    data[offset:offset + len(expected)] != expected):
                print(f"[FAIL] M3 restored caller 0x{ret:07X}: E8 or continuation mismatch")
                valid = False
    for site, target in calls:
        passed, error = verify_rel32(data, site + 5, target)
        if not passed:
            print(f"[FAIL] M3 native call: {error}")
        valid = passed and valid
    for rva, encoded in (
        (0x118E3C0, "84 C0 75 13 48 8B 83 90 0D 00 00 0F B6 50 60 C0 EA 02 F6 C2 01 74 09 48 8D 4B 10"),
        (0x2042D79, "48 8B 51 60 48 8B C2 48 C1 E8 0A 84 C3 74 27 48 8B 81 40 0B 00 00"),
        (0x2042E00, "C6 87 7B 49 00 00 01"),
        (0x11A6CCC, "C6 83 7B 49 00 00 00"),
        (0x1D8E60C, "48 8D 05 FD F6 FF FF"),
        (0x11A2E71, "44 38 A8 D5 46 01 00 75 09 44 38 A8 EA 46 01 00 74 10 44 38 A8 EB 46 01 00"),
        (0x11A3204, "44 38 A8 D5 46 01 00 75 2F 44 38 A8 EA 46 01 00 75 26"),
        (0x11A447B, "C6 80 80 47 01 00 01"),
        (0x1190F75, "C6 80 79 47 01 00 01"),
        (0x11A4BA3, "C6 80 2E 47 01 00 01"),
        (0x1B44DA0, "C7 81 28 AF 00 00 01 00 00 00 C3"),
        (0x1B400B1, "44 89 BF 28 AF 00 00"),
        (0x1B43658, "8B 8E 28 AF 00 00"),
        (0x1198A63, "83 B8 28 AF 00 00 00"),
        (0x1198ABB, "83 B8 28 AF 00 00 00"),
        (0x1B325B5, "8B 81 48 02 00 00 C3 8B 81 4C 02 00 00 C3"),
        (0x1B32E97, "39 99 44 A2 00 00"),
        (0x1B39A74, "44 89 B3 44 A2 00 00"),
        (0x1B39AC0, "44 89 B3 44 A2 00 00"),
        (0x12597D5, "C6 40 71 00"),
        (0x12598A8, "C6 40 71 01"),
        (0x12598B3, "C6 40 72 01"),
        (0x125A516, "C6 40 71 01"),
        (0x125A521, "C6 40 72 01"),
        (0x119FC3D, "41 89 8E BC 4F 00 00"),
        (0x11A27E2, "41 89 B6 BC 4F 00 00"),
        (0x1AD5640, "48 8B 41 08 48 8B 88 A0 3F 01 00 48 85 C9 74 0A F6 41 0C 0E 0F 85 16 09 2E 00 C3"),
        (0x1DB5F70, "8B 81 B8 D6 02 00 0F BA E8 01 89 81 B8 D6 02 00"
                     " 8B 81 BC D6 02 00 0F BA E8 01 89 81 BC D6 02 00 C3"),
    ):
        expected = bytes.fromhex(encoded)
        if data[rva - 0x1000:rva - 0x1000 + len(expected)] != expected:
            print(f"[FAIL] M3 native window at 0x{rva:07X}")
            valid = False
    restored = sum(len(guards) for guards in M3_REMOVED_GUARDS.values())
    print(f"[PASS] M3 native dispatch and {restored} restored caller sites"
          if valid else "[FAIL] M3 native dispatch or guard mismatch")
    return valid


def verify_pe(path: str, code: bytes, rvas: dict[str, int]) -> bool:
    if not os.path.isfile(path):
        print("[SKIP] Optional M2 PE vtable and unwind checks (game EXE not found)")
        return True

    with open(path, "rb") as exe:
        pe = exe.read()
    header, = struct.unpack_from("<I", pe, 0x3C)
    section_count, = struct.unpack_from("<H", pe, header + 6)
    optional_size, = struct.unpack_from("<H", pe, header + 20)
    sections = {}
    for index in range(section_count):
        name, virtual_size, rva, _, raw = struct.unpack_from(
            "<8sIIII", pe, header + 24 + optional_size + index * 40
        )
        sections[name.rstrip(b"\0")] = (rva, pe[raw:raw + virtual_size])

    def value(section: bytes, rva: int, fmt: str) -> int:
        start, contents = sections[section]
        return struct.unpack_from(fmt, contents, rva - start)[0]

    rdata_rva, rdata = sections[b".rdata"]
    consumers = [rdata_rva + offset for offset in range(0, len(rdata) - 7, 8)
                 if struct.unpack_from("<Q", rdata, offset)[0] == IMAGE_BASE + 0x1BB7CF0]
    valid = (len(consumers) == 102 and 0x2F88C78 in consumers and
             all(value(b".rdata", slot - 0x58 + 0xC8, "<Q") == IMAGE_BASE + 0x1BACB90 for slot in consumers))
    for slot in consumers:
        dtor = value(b".rdata", slot - 0x58, "<Q") - IMAGE_BASE
        valid = verify_rel32(code, dtor + 0x14, 0x1BA8E90)[0] and valid
    for slot, target in ((0x3408660, 0x02683A0), (0x33FEBF0, 0x0A219B0),
                         (0x2F8D7F0, 0x04A7480), (0x322BC50, 0x11960C0)):
        valid = value(b".rdata", slot, "<Q") == IMAGE_BASE + target and valid

    _, pdata = sections[b".pdata"]
    site = 0x1B611B4
    for start, end, unwind in struct.iter_unpack("<III", pdata):
        if start <= site and site + 7 <= end:
            for owner in (0x1B602E5, 0x1B602B0):
                flags = value(b".rdata", unwind, "<B") >> 3
                unwind_codes = value(b".rdata", unwind + 2, "<B")
                chain = unwind + 4 + ((unwind_codes + 1) & ~1) * 2
                valid = flags == 4 and value(b".rdata", chain, "<I") == owner and valid
                unwind = value(b".rdata", chain + 8, "<I")
            break
    else:
        valid = False
    print("[PASS] M2 PE: 102 AI lifetimes, message and phase vtables, quest update unwind"
          if valid else "[FAIL] M2 PE vtable or unwind mismatch")
    m3_valid = all(
        (start, end) in {(begin, limit) for begin, limit, _ in struct.iter_unpack("<III", pdata)}
        and start <= site < end for site, (start, end) in M3_PE_ONLY_WINDOWS.items()
    )
    m3_valid = (value(b".rdata", 0x33F9BB0, "<Q") == IMAGE_BASE + 0x1AD4B70 and
                verify_rel32(code, 0x1AD4B96, 0x1D94D30, opcode=0xE9)[0] and
                code[0x1AD4B6F - 0x1000] == 0xCC and code[0x1AD4B96 - 0x1000] == 0xC3 and m3_valid)
    for table, slot, target in (
        (0x3492CE0, 0x48, 0x1F7E1F0), (0x322BBB0, 0xB0, 0x11A2660),
        (0x33F9690, 0x10, 0x1AD5640),
        (0x2FB0BD8, 0x250, 0x572C40), (0x30A9FE0, 0x250, 0xABD290),
        (0x30AA348, 0x250, 0xABE120), (0x3215378, 0x250, 0x10AB870),
        (0x3215AC0, 0x250, 0x10AD460), (0x3471890, 0x250, 0x1E272A0),
        (0x3474858, 0x250, 0x1E43B70), (0x3474858, 0x260, 0x1E447C0),
        (0x3462130, 0x3A8, 0x1D5C8E0), (0x3465270, 0x260, 0x1D8EA10),
        (0x3465270, 0x278, 0x1D8EFF0), (0x3471890, 0x2E8, 0x1E27140),
        (0x3465270, 0x250, 0x1D8E5E0),
        (0x322BBB0, 0x30, 0x11A2860), (0x322BBB0, 0x40, 0x119A390),
        (0x322BBB0, 0x48, 0x1196A80), (0x34A6D18, 0x118, 0x2047A70),
        (0x34A6D18, 0x230, 0x20402D0), (0x34A6D18, 0x238, 0x20388D0),
        *((rvas[name], slot, target) for name in (
            "kRvaVftUGuiHudResultMenu", "kRvaVftUGuiHudClock", "kRvaVftUGuiHudQuest",
            "kRvaVftUGuiHudIconBarter", "kRvaVftUGuiHudPhoto", "kRvaVftUGuiHudCustomize",
            "kRvaVftUGuiHudWTalkChoice", "kRvaVftUGuiHudLoginBonus", "kRvaVftUGuiHudStartMenuIcon",
            "kRvaVftUGuiHudItemBase", "kRvaVftUGuiHudQuestInfo", "kRvaVftUGuiHudTutorial",
            "kRvaVftUGuiHudTutorialParts", "kRvaVftUGuiHudVoiceChat",
            "kRvaVftUGuiRingStatus", "kRvaVftUGuiEquipPlMenu", "kRvaVftUGuiStatusSideBar",
        ) for slot, target in ((0x48, 0x1FB6A70), (0x50, 0x1FB72D0), (0x58, 0x23D430),
            (0xA0, {"kRvaVftUGuiHudTutorial": 0x1E60A90,
                    "kRvaVftUGuiHudTutorialParts": 0x1E61FD0}.get(name, 0x1FB7D30)))),
    ):
        if value(b".rdata", table + slot, "<Q") != IMAGE_BASE + target:
            print(f"[FAIL] M3 PE pointer at 0x{table + slot:07X} expected 0x{target:07X}")
            m3_valid = False
    if m3_valid:
        print("[PASS] M3 native player dispatch and world HUD vtables")
    extents = {(start, end) for start, end, _ in struct.iter_unpack("<III", pdata)}
    m4b_valid = all((start, end) in extents and start <= site < end
                    for site, (start, end) in M4B_PE_WINDOWS.items())
    for table, slot, target in M4B_VTABLE_SLOTS:
        if value(b".rdata", table + slot, "<Q") != IMAGE_BASE + target:
            print(f"[FAIL] M4b PE pointer at 0x{table + slot:07X} expected 0x{target:07X}")
            m4b_valid = False
    print("[PASS] M4b PE object and closure dispatch" if m4b_valid else "[FAIL] M4b unwind or dispatch")
    return valid and m3_valid and m4b_valid


def verify_prologue_safety(name: str, rva: int, exp: bytes, kind: str, data: bytes) -> tuple[bool, str]:
    n = len(exp)
    if kind == "DrawDispatch":
        offset = rva - 0x1000
        md = Cs(CS_ARCH_X86, CS_MODE_64)
        window = data[offset - 5:offset + n + 1]
        insns = list(md.disasm(window, rva - 5))
        valid = (rva == 0x2228E15 and [i.size for i in insns] == [2, 3, 3, 4, 1] and
                 [(i.mnemonic, i.op_str) for i in insns] == [
                     ("jae", "0x2228e1c"), ("mov", "rax, qword ptr [r8]"), ("mov", "rcx, r8"),
                     ("jmp", "qword ptr [rax + 0x60]"), ("ret", ""),
                 ])
        return valid, "Native draw gates and virtual tail dispatch (Capstone)"
    if kind == "PointerLoad" and rva in M3_OPERAND_LOADS:
        _, register, singleton = M3_OPERAND_LOADS[rva]
        md = Cs(CS_ARCH_X86, CS_MODE_64)
        md.detail = True
        insns = list(md.disasm(exp, rva))
        if len(insns) != 1 or insns[0].size != 7:
            return False, "Actor projection must replace one 7-byte load"
        insn = insns[0]
        valid = (insn.op_str.startswith(f"{register}, qword ptr [rip") and
                 insn.address + insn.size + insn.operands[1].mem.disp == singleton)
        return valid, f"Actor operand {register} <- 0x{singleton:07X}"
    if kind == "PointerLoad":
        _, output = RENDER_OUTPUT_SITES[rva]
        expected = exp + bytes.fromhex(output)
        offset = rva - 0x1000
        md = Cs(CS_ARCH_X86, CS_MODE_64)
        md.detail = True
        insns = list(md.disasm(expected, rva))
        load, store = insns[0], insns[-1]
        register, sink = {
            0x1196CAE: ("rcx", "byte ptr [rcx + 0x57cd]"),
            0x1196CFF: ("rcx", "dword ptr [rcx + 0x561c]"),
        }.get(rva, ("rax", "dword ptr [rax + 0xe94"))
        valid = (offset >= 0 and data[offset:offset + len(expected)] == expected and
                 sum(i.size for i in insns) == len(expected) and load.size == 7 and
                 load.op_str.startswith(f"{register}, qword ptr [rip") and
                 load.address + load.size + load.operands[1].mem.disp == 0x51C4368 and
                 store.op_str.startswith(sink))
        return valid, "Native render load and eventual consumer (Capstone)"
    if kind == "ByteCompare":
        offset = rva - 0x1000
        md = Cs(CS_ARCH_X86, CS_MODE_64)
        insns = list(md.disasm(data[offset - 7:offset + n + 5], rva - 7))
        if rva == 0x175154F:
            tail = list(md.disasm(data[offset:offset + 15], rva))
            valid = [(i.mnemonic, i.op_str) for i in tail] == [
                ("cmp", "byte ptr [rax + 0x200], 0"), ("je", "0x17515f0"), ("mov", "al, 1"),
            ]
            return valid, "Native death-end fade comparison and branch (Capstone)"
        valid = (rva == 0x1750E37 and [i.size for i in insns] == [7, 7, 2, 3] and
                 [(i.mnemonic, i.op_str) for i in insns[1:]] ==
                 [("cmp", "byte ptr [rax + 0x200], 0"), ("je", "0x1750ea1"), ("movzx", "eax, cl")])
        return valid, "Native fade comparison, branch and live CL (Capstone)"
    if kind == "InstructionCall":
        expected = {
            0x1CF322E: ("and", "dword ptr [rbx + 0xe14], 0xffffffef"),
            0x1CF3280: ("and", "dword ptr [rbx + 0xe14], 0xffffffef"),
            0x1CF3265: ("or", "dword ptr [rbx + 0xe14], 0x10"),
            0x1CF325F: ("mov", "dword ptr [rbx + 0xe04], ecx"),
            0x1CF3A2C: ("mov", "dword ptr [rsi + 0xe04], r13d"),
            0x1CF3A26: ("mov", "dword ptr [rsi + 0xe00], ecx"),
            0x1CF37F5: ("mov", "ecx, dword ptr [rcx + 0xe14]"),
            0x1CF3A33: ("mov", "eax, dword ptr [rsi + 0xe14]"),
            0x1CF3817: ("mov", "dword ptr [rsi + 0xe14], ecx"),
            0x1CF38E8: ("mov", "dword ptr [rsi + 0xe14], ecx"),
            0x1CF3A46: ("mov", "dword ptr [rsi + 0xe14], eax"),
            0x1CF3D78: ("and", "dword ptr [rsi + 0xe14], 0xfffffdff"),
            0x102C137: ("movss", "dword ptr [rax + 0x64], xmm0"),
            0x102C143: ("movss", "dword ptr [rax + 0x68], xmm1"),
            0x1B1B940: ("mov", "dword ptr [rcx + 0x430], edx"),
            0x10232A9: ("cmp", "byte ptr [rbx + 0xd10], al"),
            0x0EF7232: ("mov", "byte ptr [rbx + 0xd10], 1"),
            0x10236CE: ("mov", "byte ptr [rbx + 0xd10], 0"),
        }
        md = Cs(CS_ARCH_X86, CS_MODE_64)
        instructions = list(md.disasm(exp, rva))
        valid = (len(instructions) == 1 and instructions[0].size == n and
                 (instructions[0].mnemonic, instructions[0].op_str) == expected.get(rva))
        return valid, "Native interaction operand (Capstone)"
    if kind == "RelativeCall":
        if n != 5 or rva not in RELATIVE_CALL_TARGETS:
            return False, "RelativeCall must identify an audited 5-byte E8 site"
        _, target = RELATIVE_CALL_TARGETS[rva]
        ok, error = verify_rel32(data, rva + n, target)
        return ok, f"RelativeCall (exact E8 -> 0x{target:07X})" if ok else error
    if kind == "VirtualCall":
        valid = rva in QUEST_EXIT_SITES and exp == bytes.fromhex("41 FF 90 A0 00 00 00")
        return valid, "VirtualCall [r8+0xA0] (7B)"
    if kind == "DirectReplace":
        if not (1 <= n <= MAX_ORIG_BYTES):
            return False, f"DirectReplace verify_len={n} outside [1, {MAX_ORIG_BYTES}]"
        off = (IMAGE_BASE + rva) - TEXT_VA
        if off < 0 or off + 14 > len(data):
            return False, "DirectReplace target out of .text bounds"
        if data[off : off + 14].find(b"\xCC\xCC") != -1:
            return False, "DirectReplace target contains CC padding within 14B patch window"
        return True, f"DirectReplace ({n}B verify, >=14B patchable)"

    # Trampoline hook checks: 14 <= len <= 24, exact instruction boundary, zero RIP-rel & branch ops
    if not (14 <= n <= MAX_ORIG_BYTES):
        return False, f"Trampoline copy_len={n} outside [14, {MAX_ORIG_BYTES}]"

    if HAS_CAPSTONE:
        md = Cs(CS_ARCH_X86, CS_MODE_64)
        md.detail = True
        va = IMAGE_BASE + rva
        insns = list(md.disasm(exp, va))
        decoded = sum(i.size for i in insns)
        if decoded != n:
            return False, f"Instruction boundary mismatch: decoded {decoded}B != {n}B"
        forbidden_groups = {
            CS_GRP_JUMP,
            CS_GRP_CALL,
            CS_GRP_RET,
            CS_GRP_INT,
            CS_GRP_IRET,
            CS_GRP_BRANCH_RELATIVE,
        }
        relocated_offset, relocated_target = RELOCATED_PROLOGUES.get(rva, (0, 0))
        for insn in insns:
            if relocated_offset and insn.address - va + insn.imm_offset == relocated_offset:
                displacement = struct.unpack_from("<i", exp, relocated_offset)[0]
                if (insn.imm_size == 4 and CS_GRP_BRANCH_RELATIVE in insn.groups and
                        insn.address + insn.size + displacement == IMAGE_BASE + relocated_target and
                        not rva <= relocated_target < rva + n):
                    relocated_offset = 0
                    continue
                return False, "Invalid audited rel32 operand"
            if relocated_offset and insn.address - va + insn.disp_offset == relocated_offset:
                rip_ref = any(op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP for op in insn.operands)
                displacement = struct.unpack_from("<i", exp, relocated_offset)[0]
                if rip_ref and insn.disp_size == 4 and insn.address + insn.size + displacement == IMAGE_BASE + relocated_target:
                    relocated_offset = 0
                    continue
                return False, "Invalid audited RIP-relative operand"
            bad_grps = forbidden_groups.intersection(insn.groups)
            if bad_grps:
                return (
                    False,
                    f"Forbidden branch/control op at +0x{insn.address - va:X}: {insn.mnemonic} {insn.op_str}",
                )
            for op in insn.operands:
                if op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP:
                    return (
                        False,
                        f"Forbidden RIP-relative operand at +0x{insn.address - va:X}: {insn.mnemonic} {insn.op_str}",
                    )
        if relocated_offset:
            return False, "Audited rel32 operand was not found"
        return True, f"Trampoline ({n}B, {len(insns)} insns, Capstone)"

    # Fallback check when capstone is unavailable
    for idx, b in enumerate(exp):
        if b in (0xE8, 0xE9, 0xEB, 0xC2, 0xC3, 0xE0, 0xE1, 0xE2, 0xE3) or (0x70 <= b <= 0x7F):
            return False, f"Fallback opcode check flagged potential branch byte 0x{b:02X} at +{idx}"
        if b == 0x0F and idx + 1 < n and (0x80 <= exp[idx + 1] <= 0x8F):
            return False, f"Fallback opcode check flagged potential jcc rel32 0F {exp[idx + 1]:02X} at +{idx}"
    return True, f"Trampoline ({n}B, fallback opcode check)"



def verify_optional_mhw_db(text_bin_path: str, data: bytes, non_code: dict[str, int]) -> bool:
    db_path = os.environ.get(
        "MHW_DB",
        os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(text_bin_path)), "..", "mhw.db")),
    )
    if not os.path.exists(db_path):
        print("[SKIP] Optional mhw.db function-start cross-check (mhw.db not found)")
        return True

    ok = True
    con = sqlite3.connect(f"file:{db_path}?mode=ro", uri=True)
    try:
        cur = con.cursor()
        hook_bad = 0
        for name, rva, exp, kind in PROLOGUES:
            va = IMAGE_BASE + rva
            if rva in M3_PE_ONLY_WINDOWS or rva in M4B_PE_WINDOWS or rva in (0x1AD4B70, 0x20E51B0):
                continue  # Verified against the PE unwind table or the lambda vtable.
            if kind == "InstructionCall" and rva == 0x1B1B940:
                off = rva - 0x1000
                if data[off - 1] == 0xCC and data[off + 6:off + 16] == b"\xC3" + b"\xCC" * 9:
                    continue  # Compact leaf has no catalog row.
                print("[FAIL] Compact sound setter extent")
                hook_bad += 1
                ok = False
                continue
            if kind == "VirtualCall" and rva == 0x1B611B4:
                continue  # Verified against the chained PE unwind extent.
            if kind in ("RelativeCall", "VirtualCall", "ByteCompare", "InstructionCall", "PointerLoad", "DrawDispatch"):
                fn_rva = {"RelativeCall": RELATIVE_CALL_TARGETS, "VirtualCall": QUEST_EXIT_SITES,
                          "ByteCompare": {0x1750E37: (0x1750D60,), 0x175154F: (0x17514D0,)}, "InstructionCall": INSTRUCTION_CALL_PARENTS,
                          "PointerLoad": {**RENDER_OUTPUT_SITES, **M3_OPERAND_LOADS},
                          "DrawDispatch": {0x2228E15: (0x2228DE0,)}}[kind][rva][0]
                row = cur.execute("SELECT end FROM functions WHERE addr = ?", (IMAGE_BASE + fn_rva,)).fetchone()
                if row and fn_rva < rva and va + len(exp) - 1 <= row[0]:
                    continue
                print(f"[FAIL] mhw.db: Hook {name} RVA=0x{rva:07X} is outside its audited function")
                hook_bad += 1
                ok = False
                continue
            row = cur.execute("SELECT size FROM functions WHERE addr = ?", (va,)).fetchone()
            if not row:
                if rva in VTABLE_ONLY_HOOK_RVAS:
                    off = (IMAGE_BASE + rva) - TEXT_VA
                    preceding = 0xC3 if rva == 0x0AD9BC0 else 0xCC
                    if off >= 1 and data[off - 1] == preceding and (rva & 0xF) == 0:
                        continue
                print(f"[FAIL] mhw.db: Hook {name} RVA=0x{rva:07X} is NOT an exact function start")
                hook_bad += 1
                ok = False
                continue
            fn_sz = int(row[0] or 0)
            min_sz = 14 if kind == "DirectReplace" else len(exp)
            if fn_sz < min_sz:
                print(f"[FAIL] mhw.db: Hook {name} RVA=0x{rva:07X} size={fn_sz} < required {min_sz}")
                hook_bad += 1
                ok = False

        call_bad = 0
        for name, rva in CALL_TARGETS:
            if rva in M3_PE_ONLY_WINDOWS or rva == 0x1AD5640:
                continue
            if rva == 0x1FB59F0:
                off = (IMAGE_BASE + rva) - TEXT_VA
                if off >= 1 and data[off - 1] == 0xCC and (rva & 0xF) == 0:
                    continue
            va = IMAGE_BASE + rva
            row = cur.execute("SELECT 1 FROM functions WHERE addr = ?", (va,)).fetchone()
            if not row:
                print(f"[FAIL] mhw.db: Call {name} RVA=0x{rva:07X} is NOT an exact function start")
                call_bad += 1
                ok = False

        for constant, (_, symbol) in EXPECTED_DATA_REFERENCES.items():
            if not symbol:
                continue
            allowed = (symbol,) if isinstance(symbol, str) else tuple(symbol)
            placeholders = ",".join("?" for _ in allowed)
            if not cur.execute(
                f"SELECT 1 FROM data WHERE addr = ? AND name IN ({placeholders})",
                (IMAGE_BASE + non_code.get(constant, 0), *allowed),
            ).fetchone():
                print(f"[FAIL] mhw.db: {constant} is not {symbol}")
                ok = False

        if ok:
            print(
                f"[PASS] mhw.db function-start check: {len(PROLOGUES)}/{len(PROLOGUES)} hooks & "
                f"{len(CALL_TARGETS)}/{len(CALL_TARGETS)} call targets verified exact"
            )
        else:
            print(f"[FAIL] mhw.db function-start check (hook_bad={hook_bad}, call_bad={call_bad})")
    finally:
        con.close()
    return ok


def verify_m4_native_windows(data: bytes) -> bool:
    windows = (
        (0x1A43338, 14, "E8 23 C2 09 00 84 C0 0F 85 DC 00 00 00 48 8B 0D 54 B9 5C 03 E8 BF EC 0F 00 48 8B C8 E8 B7 22 F6 FF 48 85 C0 74 16 48 8B 80 48 13 00 00 48 85 C0 74 0A 80 78 08 00 0F 85 AD 00 00 00"),
        (0x1F5A84A, 7, "E8 C1 AD A4 FF 40 84 F6 74 2A 48 85 C0 74 09 C6 80 7B 4C 00 00 01 EB 1C"),
        (0x119A4CC, 8, "40 38 B7 7B 4C 00 00 74 2B 39 B7 E0 49 00 00 77 08 39 B7 30 4A 00 00 76 1B 48 8B 8F B0 0D 00 00 40 88 B7 7B 4C 00 00"),
        (0x1CC69AB, 9, "E8 50 98 9B FF 48 85 C0 40 0F 94 C5 48 85 C0 75 11 48 8B D7 48 8D 8B 10 C2 01 00 E8 75 C2 9E FF EB 20"),
        (0x102BFA0, 9, "48 8B 16 48 85 D2 74 16 F6 42 0C 0E 74 10 48 8B 0D EB 2C FE 03 E8 E6 6D B1 00 84 C0 75 1D"),
        (0x1A9BD7A, 2, "40 38 B3 B6 02 00 00 74 43"),
        (0x1B1B780, 2, "8B 81 30 04 00 00 C3"),
        (0x20417BA, 5, "48 8B 05 7F D1 FC 02 33 C9 39 8F 1C 37 01 00 0F 95 C1 89 88 30 04 00 00"),
        (0x204180A, 2, "48 8B 05 2F D1 FC 02 C7 80 30 04 00 00 01 00 00 00"),
        (0x175B3DC, 3, "48 FF 80 40 49 51 00 48 8B 88 40 49 51 00 89 9C 88 3C 47 51 00"),
        # Object ownership
        (0x02BD642, 3, "E8 59 57 88 01 84 C0 75 09"),
        (0x04C6081, 3, "E8 1A CD 67 01 84 C0 74 37"),
        (0x04D340E, 3, "E8 8D F9 66 01 84 C0 0F 84 B9 00 00 00"),
        (0x1C38EE1, 3, "E8 BA 9E F0 FF 84 C0 0F 84 D5 00 00 00"),
        (0x1CFC8D4, 3, "E8 C7 64 E4 FF 84 C0 74 1A"),
        (0x20864D6, 3, "E8 C5 C8 AB FF 84 C0 74 36"),
        (0x2097372, 3, "E8 29 BA AA FF 84 C0 0F 84 35 01 00 00"),
        (0x20976E9, 3, "E8 B2 B6 AA FF 84 C0 0F 84 95 00 00 00"),
        (0x20977F9, 3, "E8 A2 B5 AA FF 84 C0 0F 84 95 00 00 00"),
        (0x20995B0, 3, "E8 EB 97 AA FF 84 C0 74 5B"),
        (0x20E5B5D, 3, "E8 3E D2 A5 FF 84 C0 0F 84 0C 01 00 00"),
        (0x20E5C60, 3, "E8 3B D1 A5 FF 84 C0 75 1F"),
        (0x20EB3F4, 3, "E8 A7 79 A5 FF 84 C0 74 21"),
        (0x20EFADD, 3, "E8 BE 32 A5 FF 84 C0 75 07"),
        (0x20FE51C, 3, "E8 7F 48 A4 FF 84 C0 0F 85 59 01 00 00"),
        (0x20FE560, 3, "E8 3B 48 A4 FF 84 C0 0F 84 08 01 00 00"),
        (0x20FE65F, 3, "E8 3C 47 A4 FF 84 C0 75 1A"),
        (0x210411C, 3, "E8 7F EC A3 FF 84 C0 74 3D"),
        (0x211636C, 3, "E8 2F CA A2 FF 84 C0 74 3A"),
        (0x21467F1, 3, "E8 AA C5 9F FF 84 C0 0F 84 1B 01 00 00"),
        (0x2148833, 3, "E8 68 A5 9F FF 84 C0 74 64"),
        # Action, stage, and world authority
        (0x11B378D, 3, "E8 0E F6 98 00 84 C0 0F 84 04 01 00 00"),
        (0x1259F11, 3, "E8 8A 8E 8E 00 84 C0 0F 84 0F 01 00 00"),
        (0x125A36F, 3, "E8 2C 8A 8E 00 3C 01 0F 85 B1 FC FF FF"),
        (0x125A3B0, 3, "E8 EB 89 8E 00 3C 01 0F 85 70 FC FF FF"),
        (0x172E645, 3, "E8 56 47 41 00 84 C0 74 20"),
        (0x172E711, 3, "E8 8A 46 41 00 84 C0 0F 84 A7 00 00 00"),
        (0x1746774, 3, "E8 27 C6 3F 00 84 C0 75 21"),
        (0x17489A3, 3, "E8 F8 A3 3F 00 84 C0 B9 06 00 00 00"),
        (0x174B38B, 3, "E8 10 7A 3F 00 84 C0 74 1A"),
        (0x17542D8, 3, "E8 C3 EA 3E 00 48 8B 4F 28 84 C0"),
        (0x1766252, 3, "E8 49 CB 3D 00 84 C0 74 37"),
        (0x1769FCA, 3, "E8 D1 8D 3D 00 84 C0 0F 84 40 01 00 00"),
        (0x17742C4, 3, "E8 D7 EA 3C 00 84 C0 74 1B"),
        (0x177493B, 3, "E8 60 E4 3C 00 84 C0 0F 84 23 01 00 00"),
        (0x1774959, 3, "E8 42 E4 3C 00 84 C0 74 1D"),
        (0x17749A2, 3, "E8 F9 E3 3C 00 84 C0 74 1D"),
        (0x17749E8, 3, "E8 B3 E3 3C 00 84 C0 74 1D"),
        (0x1774A1F, 3, "E8 7C E3 3C 00 84 C0 74 1D"),
        (0x1774AA8, 3, "E8 F3 E2 3C 00 84 C0 74 36"),
        (0x177707E, 3, "E8 1D BD 3C 00 84 C0 74 4D"),
        (0x1786D7F, 3, "E8 1C C0 3B 00 84 C0 74 3C"),
        (0x179284B, 3, "E8 50 05 3B 00 84 C0 74 25"),
        (0x17985FE, 3, "E8 9D A7 3A 00 84 C0 74 49"),
        (0x2038029, 3, "E8 72 AD B0 FF 48 8B 8F A8 06 00 00 BA 05 00 00 00"),
        (0x203814C, 3, "E8 4F AC B0 FF 84 C0 75 08"),
        (0x2039FB0, 3, "E8 EB 8D B0 FF 84 C0 0F 84 94 00 00 00"),
        (0x203A774, 3, "E8 27 86 B0 FF 84 C0 74 14"),
        (0x2045EBE, 3, "E8 DD CE AF FF F6 D8 1B FF"),
        # View and input
        (0x02BD9E4, 3, "E8 B7 53 88 01 84 C0 0F 84 6C 01 00 00"),
        (0x0AD9BF3, 3, "E8 A8 91 06 01 44 0F B6 C0 48 8B D7"),
        (0x12FDEC8, 3, "E8 D3 4E 84 00 84 C0 74 19"),
        (0x1750DDC, 3, "E8 BF 1F 3F 00 84 C0 74 13"),
        (0x1750E03, 3, "E8 98 1F 3F 00 84 C0 0F 84 A7 00 00 00"),
        (0x175151C, 3, "E8 7F 18 3F 00 84 C0 74 13"),
        (0x17515A4, 3, "E8 F7 17 3F 00 84 C0 74 AF"),
        (0x1F79DC3, 3, "E8 D8 8F BC FF 84 C0 74 31"),
        (0x203C7A1, 3, "E8 FA 65 B0 FF 33 DB 0F B6 E8"),
        (0x204D4EB, 3, "E8 B0 58 AF FF 44 0F B6 C0 48 8B D7"),
        (0x2080A91, 3, "E8 0A 23 AC FF 84 C0 74 20"),
        (0x210E91E, 3, "E8 7D 44 A3 FF 44 0F B6 C0 48 8B D7"),
        (0x211FEE6, 3, "E8 B5 2E A2 FF 44 0F B6 C0 48 8B D6"),
        (0x213CAF2, 3, "E8 A9 62 A0 FF 44 0F B6 C0 48 8B D7"),
        (0x02C30DD, 3, "E8 2E EF 87 01 48 3B F8 0F B6 CB"),
        (0x1216594, 3, "E8 77 BA 92 00 48 8B F8 48 85 C0"),
        (0x1B19A40, 3, "E8 CB 85 02 00 48 8B C8 E8 C3 BB E8 FF"),
        (0x1B19B50, 3, "E8 BB 84 02 00 48 8B C8 E8 B3 BA E8 FF"),
        (0x1B19C70, 3, "E8 9B 83 02 00 48 8B C8 E8 93 B9 E8 FF"),
        (0x1B19D1D, 3, "E8 EE 82 02 00 48 8B C8 E8 E6 B8 E8 FF"),
        (0x1B19DBD, 3, "E8 4E 82 02 00 48 8B C8 E8 46 B8 E8 FF"),
        # Scene lighting
        (0x0B42346, 3, "E8 C5 32 E6 00 48 8B D8 48 85 C0"),
        (0x0B4272D, 3, "E8 DE 2E E6 00 48 8B D8 48 85 C0"),
        (0x1774B0B, 3, "E8 00 0B 23 00 48 85 C0 74 15"),
        (0x2035611, 3, "E8 FA FF 96 FF 48 8B D8 48 85 C0"),
        (0x20E5BA8, 2, "48 8D 05 A1 01 00 00 48 89 44 24 28"),
        (0x20FE5AB, 2, "48 8D 05 3E 02 00 00 48 89 44 24 28"),
        (0x20E51B0, 5, "4C 8B D1 45 8B 09 4D 8B 00 48 8B 12 48 8B 49 18"),
        (0x177EFCF, 6, "48 FF 83 68 BD 00 00 48 8D 8B B0 8E 00 00 48 69 83 68 BD 00 00 B8 00 00 00 83 4D C7 01 48 8D 55 97 48 03 C8"),
        (0x177F1D6, 6, "48 FF 87 68 BD 00 00 48 8D 8F B0 8E 00 00 48 69 87 68 BD 00 00 B8 00 00 00 83 4D B7 01 48 8D 55 87 48 03 C8"),
        (0x1AD9D51, 5, "48 69 F8 B8 00 00 00 48 03 FB 48 8D B7 68 8F 00 00 48 8B 06 48 85 C0"),
        (0x1AD9DB4, 7, "48 8B 97 80 8F 00 00 48 85 D2 74 06 F6 42 0C 0E 75 03 48 8B D5 E8 22 DF 4D 00"),
        (0x11B37F4, 3, "BA 05 00 00 00 E8 52 EC 89 00 49 8B 87 B0 0D 00 00"),
        (0x11B3873, 4, "44 8B C3 E8 05 20 8A 00 49 8B 8F B0 0D 00 00 BA 80 00 00 00"),
        (0x11B3890, 4, "48 8B 0D 99 B4 E5 03 8B D0 E8 22 A0 99 00 48 8B 05 FB B3 E5 03"),
        (0x1B1A0E9, 3, "E8 E2 05 00 00 83 BB DC EB 00 00 06 74 0A"),
        (0x210E92D, 3, "E8 AE C1 A0 FF 80 BF 40 1B 00 00 00 74 33"),
        (0x1754460, 3, "E8 8B 64 3C 00 48 8B 05 D4 01 A7 03 80 B8 FD 46 01 00 00"),
        (0x1754475, 2, "48 8B 05 EC FE A6 03 C6 80 EA EB 00 00 02"),
        (0x203A78C, 3, "E8 7F E3 B0 FF 0F B6 9F 26 76 00 00 33 D2"),
        (0x19A5623, 3, "E8 78 D7 19 00 84 C0 75 08"),
        (0x2080A60, 5, "48 8B 90 D8 01 00 00 48 85 D2 74 4E 8B 4A 0C F6 C1 0E"),
        (0x1750EA1, 1, "F3 0F 10 05 B7 EF 6F 01"),
    )
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    valid = True
    for rva, count, encoded in windows:
        expected = bytes.fromhex(encoded)
        off = rva - 0x1000
        actual = data[off:off + len(expected)]
        instructions = list(md.disasm(actual, rva))
        if actual != expected or len(instructions) != count or sum(i.size for i in instructions) != len(expected):
            print(f"[FAIL] M4 native window at 0x{rva:07X}")
            valid = False
    if valid:
        print(f"[PASS] M4 native decision and continuation windows: {len(windows)}/{len(windows)} exact")
    return valid


def read_dir_sources(root_dir: str, ext: str) -> str:
    parts: list[str] = []
    for dirpath, _, filenames in os.walk(root_dir):
        for fn in sorted(filenames):
            if fn.endswith(ext):
                with open(os.path.join(dirpath, fn), "r", encoding="utf-8") as f:
                    parts.append(f.read())
    return "\n".join(parts)


def main() -> int:
    for p in (DEFAULT_BIN, ENGINE_DIR, HOOKS_DIR):
        if not os.path.exists(p):
            print(f"[FAIL] Required path not found: {p}")
            return 2

    if not HAS_CAPSTONE:
        print("[WARN] capstone not installed; trampoline safety check uses fallback opcode scan")

    with open(DEFAULT_BIN, "rb") as f:
        data = f.read()
    engine_text = read_dir_sources(ENGINE_DIR, ".h")
    hooks_text = read_dir_sources(HOOKS_DIR, ".cpp")

    ok = True
    text_rva_start = TEXT_VA - IMAGE_BASE
    text_rva_end = text_rva_start + len(data)

    all_rvas = parse_rva_constants(engine_text)
    cpp_hooks = {k: v for k, v in all_rvas.items() if k.startswith("kRvaHook")}
    cpp_fns = {k: v for k, v in all_rvas.items() if k.startswith("kRvaFn")}
    cpp_rets = {k: v for k, v in all_rvas.items() if k.startswith("kRvaRet")}
    cpp_non_code = {k: v for k, v in all_rvas.items() if k.startswith(NON_CODE_RVA_PREFIXES)}

    accounted = set(cpp_hooks) | set(cpp_fns) | set(cpp_rets) | set(cpp_non_code)
    unaccounted = set(all_rvas) - accounted
    if unaccounted:
        print(f"[FAIL] Unclassified kRva* constants in engine_1523.h: {sorted(unaccounted)}")
        ok = False

    # 1. Cross-check kRvaHook* set vs PROLOGUES
    prologue_by_rva = {rva: (name, exp, kind) for name, rva, exp, kind in PROLOGUES}
    if len(prologue_by_rva) != len(PROLOGUES):
        print("[FAIL] Duplicate RVA inside PROLOGUES list")
        ok = False
    if set(cpp_hooks.values()) != set(prologue_by_rva.keys()) or len(cpp_hooks) != len(PROLOGUES):
        diff = set(cpp_hooks.values()) ^ set(prologue_by_rva.keys())
        print(
            f"[FAIL] Hook RVA set mismatch between engine_1523.h ({len(cpp_hooks)}) and test ({len(PROLOGUES)}): "
            f"diff={[hex(x) for x in sorted(diff)]}"
        )
        ok = False

    # 2. Cross-check kRvaFn* set vs CALL_TARGETS
    call_rva_set = {rva for _, rva in CALL_TARGETS}
    if len(call_rva_set) != len(CALL_TARGETS):
        print("[FAIL] Duplicate RVA inside CALL_TARGETS list")
        ok = False
    if set(cpp_fns.values()) != call_rva_set or len(cpp_fns) != len(CALL_TARGETS):
        diff = set(cpp_fns.values()) ^ call_rva_set
        print(
            f"[FAIL] Call-target RVA set mismatch between engine_1523.h ({len(cpp_fns)}) and test ({len(CALL_TARGETS)}): "
            f"diff={[hex(x) for x in sorted(diff)]}"
        )
        ok = False

    # 3. Verify every prologue against text_1523.bin + Capstone trampoline/direct-replace safety
    for name, rva, exp, kind in PROLOGUES:
        off = (IMAGE_BASE + rva) - TEXT_VA
        got = data[off : off + len(exp)]
        if got != exp:
            print(f"[FAIL] Hook {name:<36s} RVA=0x{rva:07X} byte mismatch\n  exp={exp.hex(' ')}\n  got={got.hex(' ')}")
            ok = False
            continue
        safe_ok, safe_msg = verify_prologue_safety(name, rva, exp, kind, data)
        if safe_ok:
            print(f"[PASS] Hook {name:<36s} RVA=0x{rva:07X} {safe_msg}")
        else:
            print(f"[FAIL] Hook {name:<36s} RVA=0x{rva:07X} {safe_msg}")
            ok = False

    for name, rva, exp, kind in NATIVE_INPUT_ENTRIES:
        valid, detail = verify_prologue_safety(name, rva, exp, kind, data)
        if not valid or data[rva - 0x1000:rva - 0x1000 + len(exp)] != exp:
            print(f"[FAIL] Native input: {name} at 0x{rva:07X} {detail}")
            ok = False

    # 4. Verify exact (kRvaHook*, kPrologue*) pairing & kind in InstallAllHooks() + RemoveAllHooksInternal()
    cpp_prologues = parse_prologues_in_cpp(hooks_text)
    installs = parse_hook_installations(hooks_text)
    removals = parse_hook_removals(hooks_text)
    seen_rvas: set[int] = set()
    used_prologues: set[str] = set()
    installed_hk_vars: list[str] = []
    pair_ok = True

    for inst in installs:
        rva_const = inst["rva_const"]
        pro_const = inst["prologue_const"]
        sz_const = inst["sizeof_const"]
        hk_var = inst["hk_var"]
        kind = inst["kind"]
        if not rva_const or not pro_const or not hk_var:
            print(f"[FAIL] InstallAllHooks(): could not parse hook install entry: {inst}")
            pair_ok = False
            continue
        if pro_const != sz_const:
            print(f"[FAIL] InstallAllHooks(): {rva_const} passes {pro_const} with sizeof({sz_const})")
            pair_ok = False
            continue
        if rva_const not in cpp_hooks:
            print(f"[FAIL] InstallAllHooks(): unknown hook RVA constant {rva_const}")
            pair_ok = False
            continue
        if pro_const not in cpp_prologues:
            print(f"[FAIL] InstallAllHooks(): unknown prologue constant {pro_const}")
            pair_ok = False
            continue

        rva = cpp_hooks[rva_const]
        if rva in seen_rvas:
            print(f"[FAIL] InstallAllHooks(): duplicate installation of {rva_const} (0x{rva:07X})")
            pair_ok = False
        seen_rvas.add(rva)
        used_prologues.add(pro_const)
        installed_hk_vars.append(hk_var)

        if rva not in prologue_by_rva:
            print(f"[FAIL] InstallAllHooks(): {rva_const} (0x{rva:07X}) not in PROLOGUES")
            pair_ok = False
            continue

        exp_name, exp_bytes, exp_kind = prologue_by_rva[rva]
        actual_bytes = cpp_prologues[pro_const]
        if actual_bytes != exp_bytes:
            print(
                f"[FAIL] Pairing mismatch for {rva_const} ({exp_name}, 0x{rva:07X}) <-> {pro_const}:\n"
                f"  exp={exp_bytes.hex(' ')}\n  got={actual_bytes.hex(' ')}"
            )
            pair_ok = False
        expected_offset, _ = RELOCATED_PROLOGUES.get(rva, (0, 0))
        if int(inst["rel32_offset"]) != expected_offset:
            print(f"[FAIL] Relocation offset mismatch for {exp_name}")
            pair_ok = False
        if kind != exp_kind:
            print(
                f"[FAIL] Hook kind mismatch for {rva_const} ({exp_name}): "
                f"game_hooks.cpp uses {kind}, expected {exp_kind}"
            )
            pair_ok = False

    missing_installs = set(prologue_by_rva.keys()) - seen_rvas
    if missing_installs:
        names = [f"{prologue_by_rva[r][0]}(0x{r:07X})" for r in sorted(missing_installs)]
        print(f"[FAIL] InstallAllHooks(): missing {len(missing_installs)} hook(s): {', '.join(names)}")
        pair_ok = False

    unused_prologues = set(cpp_prologues.keys()) - used_prologues
    if unused_prologues:
        print(f"[FAIL] game_hooks.cpp: unused kPrologue* definitions: {sorted(unused_prologues)}")
        pair_ok = False

    installed_hooks = set(installed_hk_vars)
    removed_hooks = set(removals)
    if (
        installed_hooks != removed_hooks
        or len(installed_hk_vars) != len(installed_hooks)
        or len(removals) != len(removed_hooks)
    ):
        missing_rm = installed_hooks - removed_hooks
        extra_rm = removed_hooks - installed_hooks
        print(
            f"[FAIL] RemoveAllHooksInternal() mismatch: installed={len(installed_hk_vars)}, "
            f"removed={len(removals)}, missing={sorted(missing_rm)}, extra={sorted(extra_rm)}"
        )
        pair_ok = False

    if pair_ok:
        print(
            f"[PASS] Pairing check: {len(installs)}/{len(PROLOGUES)} (kRvaHook*, kPrologue*) pairs, "
            f"kinds, sizeof() & RemoveAllHooksInternal() verified exact"
        )
    else:
        ok = False

    # 5. Verify all call targets have valid non-padding bytes in .text
    bad_calls = 0
    for name, rva in CALL_TARGETS:
        off = (IMAGE_BASE + rva) - TEXT_VA
        if not (0 <= off < len(data) - 16 and data[off] not in (0xCC, 0x00)):
            print(f"[FAIL] Call {name:<36s} RVA=0x{rva:07X} invalid head")
            bad_calls += 1
            ok = False
    if bad_calls == 0:
        print(f"[PASS] Call targets: {len(CALL_TARGETS)}/{len(CALL_TARGETS)} valid .text heads")

    pouch_edges = (
        (0x1895589, 0x1895930),  # modifyItemPouch -> native pouch slots
        (0x18955BC, 0x1895750),  # modifyItemPouch -> native box slots
        (0x1895C4E, 0x1351920),  # depleted stack -> order removal
        (0x1895C5A, 0x1B42010),  # depleted stack -> selected hunter
        (0x1895572, 0x09DA4D0),  # account subtype -> selected-save bookkeeping
        (0x09DA56B, 0x1B8DBB0),
        (0x09D718C, 0x1B8DBB0),
        (0x1896EE9, 0x1B8DBB0),  # native pouch count
        (0x18970CC, 0x1B8DBB0),  # native buy capacity
        (0x1897D62, 0x1B8DBB0),  # native can-add policy
        (0x1898F62, 0x18951E0),  # native loot grant
    )
    for site, target in pouch_edges:
        valid, detail = verify_rel32(data, site + 5, target)
        if not valid:
            print(f"[FAIL] Native pouch call: {detail}")
            ok = False

    for ret, target in M1_NATIVE_CALLS:
        valid, detail = verify_rel32(data, ret, target)
        if not valid:
            print(f"[FAIL] M1 native call: {detail}")
            ok = False
    for rva, expected in M1_TRANSIENT_STORES:
        offset = rva - 0x1000
        if data[offset:offset + len(expected)] != expected:
            print(f"[FAIL] M1 sPlayer store at 0x{rva:07X}")
            ok = False

    # 6. Verify kRvaRet* exact E8 call sites (kRvaRetPlMasterPreMoveReqGesture -> 0x20449D0)
    ret_ok = True
    if set(cpp_rets.keys()) != set(EXPECTED_RET_RVA_TARGETS.keys()):
        print(f"[FAIL] kRvaRet* set mismatch: engine={sorted(cpp_rets)}, test={sorted(EXPECTED_RET_RVA_TARGETS)}")
        ret_ok = False
    for rname, expected_target in EXPECTED_RET_RVA_TARGETS.items():
        if rname in cpp_rets:
            ret_rva = cpp_rets[rname]
            site_ok, err = verify_rel32(data, ret_rva, expected_target)
            if site_ok:
                print(f"[PASS] RetSite {rname:<33s} RVA=0x{ret_rva:07X} exact E8 -> 0x{expected_target:07X}")
            else:
                print(f"[FAIL] RetSite {rname:<33s} {err}")
                ret_ok = False
    ok = ret_ok and ok

    # 7. Verify all non-code kRva* constants lie in valid PE image non-.text RVA range
    non_code_bad = 0
    for name, rva in sorted(cpp_non_code.items()):
        if not (text_rva_end <= rva < IMAGE_RVA_MAX):
            print(
                f"[FAIL] DataRVA {name:<33s} RVA=0x{rva:07X} outside [0x{text_rva_end:07X}, 0x{IMAGE_RVA_MAX:07X})"
            )
            non_code_bad += 1
            ok = False
    if non_code_bad == 0:
        print(
            f"[PASS] Non-code RVAs: {len(cpp_non_code)}/{len(cpp_non_code)} in valid PE image range "
            f"[0x{text_rva_end:07X}, 0x{IMAGE_RVA_MAX:07X})"
        )

    disassembler = Cs(CS_ARCH_X86, CS_MODE_64)
    disassembler.detail = True
    data_checks = 0
    for name, (site, _) in EXPECTED_DATA_REFERENCES.items():
        start = IMAGE_BASE + site - TEXT_VA
        insn = next(disassembler.disasm(data[start:start + 15], site, count=1), None)
        refs = {insn.address + insn.size + operand.mem.disp for operand in insn.operands
                if operand.type == X86_OP_MEM and operand.mem.base == X86_REG_RIP} if insn else set()
        if cpp_non_code.get(name) not in refs:
            print(f"[FAIL] DataRVA {name} does not match RIP-relative reference at 0x{site:07X}")
            ok = False
        else:
            data_checks += 1
    if data_checks == len(EXPECTED_DATA_REFERENCES):
        print(f"[PASS] Pass 10 data RVAs: {data_checks}/{data_checks} exact RIP-relative references")

    # 8. Verify native dispatch edges and generic getter independence.
    for detour in ("Detour_SPlayerIsMainPlayer", "Detour_SPlayerGetMainPlayer",
                   "Detour_GetHmControllerIfMainPlayer"):
        body = extract_function_body(hooks_text, rf"\b{detour}\([^\n]+\)\s*\{{")
        if not body or "_ReturnAddress" in body:
            print(f"[FAIL] {detour} must resolve context without caller inspection")
            ok = False
    ok = verify_group_a_packet_paths(data) and ok
    ok = verify_m1_caller_paths(data) and ok
    ok = verify_m2_paths(data, all_rvas) and ok
    ok = verify_m3_native_edges(data) and ok
    ok = verify_m4_native_windows(data) and ok
    ok = verify_pe(GAME_EXE, data, all_rvas) and ok

    # 9. Optional mhw.db exact function-start & function-size cross-check
    ok = verify_optional_mhw_db(DEFAULT_BIN, data, cpp_non_code) and ok

    print("\nALL CHECKS PASSED." if ok else "\nSOME CHECKS FAILED.")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
