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
SRC_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "src"))
ENGINE_H = os.path.join(SRC_DIR, "engine_1523.h")
CALLER_TABLES_H = os.path.join(SRC_DIR, "caller_tables.h")
GAME_HOOKS_CPP = os.path.join(SRC_DIR, "game_hooks.cpp")

# (display_name, rva, expected_bytes, hook_kind)
# 153 hooks: 129 Trampoline, 22 DirectReplace, and 2 RelativeCall.
PROLOGUES = [
    ("uWp02::move", 0x211F780, bytes.fromhex("4C 8B DC 57 48 83 EC 60 48 8B 81 B0 09 00 00"), "Trampoline"),
    ("uWp10Insect::move (outer)", 0x213CA40, bytes.fromhex("40 57 48 81 EC 90 00 00 00 8B 91 48 0A 00 00"), "Trampoline"),
    ("uHumanClaw::init", 0x0AD8FD0, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("uHumanClaw::move", 0x0AD9BC0, bytes.fromhex("40 53 57 48 83 EC 28 48 8B 91 30 18 00 00"), "Trampoline"),
    ("uShellAskill016Dodge::onMessage", 0x2077A30, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20"), "Trampoline"),
    ("PlMaster::updateAimEffect camera fade", 0x11A6AB2, bytes.fromhex("E8 99 02 00 00"), "RelativeCall"),
    ("PlMaster::updateAimEffect cross-player fade", 0x11A6CDF, bytes.fromhex("E8 FC 8E 0F 00"), "RelativeCall"),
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
    ("sMhCamera::returnToMainPlayerCamInstant", 0x1AC4DD0, bytes.fromhex("40 53 48 83 EC 40 F3 0F 10 05 92 B0 38 01"), "DirectReplace"),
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
        "sMhGUI::actBtnBlocked",
        0x1ADF560,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x92, 0x47, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "sMhGUI::actBtnCycleIcon",
        0x1AE4230,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x48, 0x8D, 0x6C, 0x24, 0xA9, 0x48, 0x81, 0xEC, 0xF0, 0x00, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "sInput::actBtnCycle",
        0x18BCDC0,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0xD9, 0x8B, 0xD1, 0x48, 0x8B, 0x0D, 0x87]),
        "DirectReplace",
    ),
    (
        "sItem::canAddItem",
        0x1897D00,
        bytes([0x40, 0x56, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0xF1, 0x81, 0xF9, 0xCC, 0x00, 0x00, 0x00]),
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
        "PlMaster::wideRangeHeal",
        0x119F9D0,
        bytes([0x48, 0x8B, 0xC4, 0x53, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x68, 0x4C, 0x8B, 0xF1, 0x48, 0x89, 0x68, 0x18]),
        "Trampoline",
    ),
    (
        "uPlayer::consumeItem",
        0x1F7BEE0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0xEA, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
    (
        "sItem::getPouchCountInner",
        0x1896EC0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20]),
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
        "sMhPad::rumbleA",
        0x1B16F80,
        bytes([0x44, 0x8B, 0xCA, 0x41, 0x8B, 0xC0, 0x48, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00, 0x48, 0x03, 0xD1]),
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
        "sScreenBlur::setC",
        0x0FCC550,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF3, 0x0F, 0x11, 0x49, 0x34, 0x48, 0x8B, 0xD9]),
        "Trampoline",
    ),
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
        "sMhPad::getStickMag",
        0x1B15C90,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "sMhPad::getStickX",
        0x1B15DA0,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "sMhPad::getStickY",
        0x1B15E70,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20]),
        "Trampoline",
    ),
    (
        "sMhPad::isRawBtn",
        0x1B16420,
        bytes([0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x41, 0x8B, 0xC1, 0x41, 0x8B, 0xD8, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00]),
        "Trampoline",
    ),
    (
        "sMhPad::isAction",
        0x1B16580,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18]),
        "Trampoline",
    ),
    (
        "sMhPad::isActionHeld",
        0x1B16640,
        bytes([0x41, 0x8B, 0xC0, 0x4C, 0x8B, 0xC9, 0x4C, 0x69, 0xC0, 0xD0, 0x08, 0x00, 0x00, 0x85, 0xD2]),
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
        "sMhKb::isActionHeldThresh",
        0x0485A60,
        bytes([0x4C, 0x8B, 0x05, 0xF1, 0xEA, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00]),
        "DirectReplace",
    ),
    (
        "sMhMouse::isActionHeldThresh",
        0x0489030,
        bytes([0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0x29, 0x74, 0x24, 0x20]),
        "Trampoline",
    ),
    (
        "sMhPad::isBtnHeldThresh",
        0x1B166A0,
        bytes([0x44, 0x8B, 0xD2, 0x4C, 0x8B, 0xC1, 0x85, 0xD2, 0x75, 0x5E, 0x8B, 0x81, 0xAC, 0x0B]),
        "DirectReplace",
    ),
    (
        "sMhKb::isActionDown",
        0x0485AA0,
        bytes([0x4C, 0x8B, 0x05, 0xB1, 0xEA, 0xD3, 0x04, 0x4C, 0x8B, 0xC9, 0x41, 0x8B, 0x80, 0x58]),
        "DirectReplace",
    ),
    (
        "sMhMouse::isActionDown",
        0x04890B0,
        bytes([0x48, 0x83, 0xEC, 0x08, 0x4C, 0x8B, 0xC9, 0x48, 0x8B, 0x0D, 0x9A, 0xB4, 0xD3, 0x04]),
        "DirectReplace",
    ),
]

# Vtable-only methods missing from the static mhw.db functions table.
VTABLE_ONLY_HOOK_RVAS = {
    0x211F780,
    0x213CA40,
    0x0AD9BC0,
    0x24233B0,  # uNewDofFilter::draw
    0x2481900,  # uRadialBlurFilter::draw
    0x1C27A40,  # uDepthColorFilter::draw
    0x17A8040,  # cActUseItemModoridama::onUpdate
    0x1B96DA0,  # sWwiseBgmManager::move
    0x1FA11A0,  # uMhCamera::move
}

# (containing function, original call target) for each RelativeCall hook.
RELATIVE_CALL_TARGETS = {
    0x11A6AB2: (0x11A6AA0, 0x11A6D50),
    0x11A6CDF: (0x11A6AA0, 0x129FBE0),
}

# 198 engine call targets from engine_1523.h.
CALL_TARGETS = [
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
    ("PassiveObject::check", 0x13E61D0),
    ("cEmPopHolder::canCarve", 0x0AFE450),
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
    ("sMhRender::addFilter", 0x226CB90),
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
]

NON_CODE_RVA_PREFIXES = (
    "kRvaGlobal",
    "kRvaData",
    "kRvaVft",
    "kRvaDti",
    "kRvaFloat",
    "kRvaPtr",
)

EXPECTED_RET_RVA_TARGETS = {
    "kRvaRetPlMasterPreMoveReqGesture": 0x20449D0,  # uPlayer::requestGesture
}


def parse_u32_array(cpp_text: str, var_name: str, src_path: str) -> list[int]:
    m = re.search(
        rf"constexpr\s+std::uint32_t\s+{re.escape(var_name)}\[\]\s*=\s*\{{(.*?)\}};",
        cpp_text,
        re.DOTALL,
    )
    if not m:
        raise ValueError(f"Array {var_name} not found in {src_path}")
    vals = []
    for line in m.group(1).splitlines():
        code = line.split("//", 1)[0]
        for tok in re.findall(r"0x([0-9A-Fa-f]+)U?", code):
            vals.append(int(tok, 16))
    return vals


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


def parse_hook_installations(hooks_text: str) -> list[dict[str, str]]:
    body = extract_function_body(hooks_text, r"bool\s+InstallAllHooks\s*\(\s*\)\s*\{")
    installs: list[dict[str, str]] = []
    call_re = re.compile(
        r"Install(Trampoline|DirectReplace|RelativeCall)Hook\s*\((.*?)\)\s*;",
        re.DOTALL,
    )
    for m in call_re.finditer(body):
        kind = m.group(1)
        args = m.group(2)
        hk_m = re.search(r"\b(g_hk_\w+)\b", args)
        rva_m = re.search(r"g_base\s*\+\s*(kRvaHook\w+)\b", args)
        pro_m = re.search(r"\b(kPrologue\w+)\s*,\s*sizeof\s*\(\s*(kPrologue\w+)\s*\)", args)
        installs.append(
            {
                "kind": kind,
                "hk_var": hk_m.group(1) if hk_m else "",
                "rva_const": rva_m.group(1) if rva_m else "",
                "prologue_const": pro_m.group(1) if pro_m else "",
                "sizeof_const": pro_m.group(2) if pro_m else "",
            }
        )
    return installs


def parse_hook_removals(hooks_text: str) -> list[str]:
    body = extract_function_body(hooks_text, r"(?:void|bool)\s+RemoveAllHooksInternal\s*\(\s*\)\s*\{")
    return re.findall(r"RemoveHook\s*\(\s*(g_hk_\w+)\s*\)", body)


def verify_e8_call(data: bytes, ret_rva: int, target_rva: int) -> tuple[bool, str]:
    call_rva = ret_rva - 5
    off = (IMAGE_BASE + call_rva) - TEXT_VA
    if not (0 <= off <= len(data) - 5) or data[off] != 0xE8:
        return False, f"ret_rva=0x{ret_rva:07X} is not preceded by E8 call"
    rel32 = struct.unpack_from("<i", data, off + 1)[0]
    actual_target = (ret_rva + rel32) & 0xFFFFFFFF
    if actual_target != target_rva:
        return (
            False,
            f"ret_rva=0x{ret_rva:07X} calls 0x{actual_target:07X}, expected 0x{target_rva:07X}",
        )
    return True, ""


def verify_prologue_safety(name: str, rva: int, exp: bytes, kind: str, data: bytes) -> tuple[bool, str]:
    n = len(exp)
    if kind == "RelativeCall":
        if n != 5 or rva not in RELATIVE_CALL_TARGETS:
            return False, "RelativeCall must identify an audited 5-byte E8 site"
        _, target = RELATIVE_CALL_TARGETS[rva]
        ok, error = verify_e8_call(data, rva + n, target)
        return ok, f"RelativeCall (exact E8 -> 0x{target:07X})" if ok else error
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
        for insn in insns:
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
        return True, f"Trampoline ({n}B, {len(insns)} insns, clean Capstone)"

    # Fallback check when capstone is unavailable
    for idx, b in enumerate(exp):
        if b in (0xE8, 0xE9, 0xEB, 0xC2, 0xC3, 0xE0, 0xE1, 0xE2, 0xE3) or (0x70 <= b <= 0x7F):
            return False, f"Fallback opcode check flagged potential branch byte 0x{b:02X} at +{idx}"
        if b == 0x0F and idx + 1 < n and (0x80 <= exp[idx + 1] <= 0x8F):
            return False, f"Fallback opcode check flagged potential jcc rel32 0F {exp[idx + 1]:02X} at +{idx}"
    return True, f"Trampoline ({n}B, fallback opcode check)"


def verify_ret_rva_table(
    data: bytes,
    cpp_text: str,
    src_path: str,
    var_name: str,
    expected_count: int,
    target_rva: int,
) -> bool:
    rvas = parse_u32_array(cpp_text, var_name, src_path)
    ok = True
    if len(rvas) != expected_count:
        print(f"[FAIL] {var_name}: expected {expected_count} entries, got {len(rvas)}")
        ok = False
    for i in range(1, len(rvas)):
        if not (rvas[i - 1] < rvas[i]):
            print(f"[FAIL] {var_name}: not strictly ascending at idx {i}: 0x{rvas[i-1]:07X} >= 0x{rvas[i]:07X}")
            ok = False
    bad_sites = 0
    for ret_rva in rvas:
        site_ok, err = verify_e8_call(data, ret_rva, target_rva)
        if not site_ok:
            print(f"[FAIL] {var_name}: {err}")
            bad_sites += 1
            ok = False
    if ok:
        print(
            f"[PASS] Table {var_name:<35s} {len(rvas)}/{expected_count} exact E8 calls -> 0x{target_rva:07X}"
        )
    else:
        print(f"[FAIL] Table {var_name:<35s} ({bad_sites} invalid sites)")
    return ok


def verify_optional_mhw_db(text_bin_path: str, data: bytes) -> bool:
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
            if kind == "RelativeCall":
                fn_rva, _ = RELATIVE_CALL_TARGETS[rva]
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
            va = IMAGE_BASE + rva
            row = cur.execute("SELECT 1 FROM functions WHERE addr = ?", (va,)).fetchone()
            if not row:
                print(f"[FAIL] mhw.db: Call {name} RVA=0x{rva:07X} is NOT an exact function start")
                call_bad += 1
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


def main() -> int:
    for p in (DEFAULT_BIN, ENGINE_H, CALLER_TABLES_H, GAME_HOOKS_CPP):
        if not os.path.exists(p):
            print(f"[FAIL] Required file not found: {p}")
            return 2

    if not HAS_CAPSTONE:
        print("[WARN] capstone not installed; trampoline safety check uses fallback opcode scan")

    with open(DEFAULT_BIN, "rb") as f:
        data = f.read()
    with open(ENGINE_H, "r", encoding="utf-8") as f:
        engine_text = f.read()
    with open(CALLER_TABLES_H, "r", encoding="utf-8") as f:
        tables_text = f.read()
    with open(GAME_HOOKS_CPP, "r", encoding="utf-8") as f:
        hooks_text = f.read()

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

    # 6. Verify kRvaRet* exact E8 call sites (kRvaRetPlMasterPreMoveReqGesture -> 0x20449D0)
    ret_ok = True
    if set(cpp_rets.keys()) != set(EXPECTED_RET_RVA_TARGETS.keys()):
        print(f"[FAIL] kRvaRet* set mismatch: engine={sorted(cpp_rets)}, test={sorted(EXPECTED_RET_RVA_TARGETS)}")
        ret_ok = False
    for rname, expected_target in EXPECTED_RET_RVA_TARGETS.items():
        if rname in cpp_rets:
            ret_rva = cpp_rets[rname]
            site_ok, err = verify_e8_call(data, ret_rva, expected_target)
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

    # 8. Verify caller_tables.h E8 return-RVA tables and zero Deny/ExternalAllow overlap
    ok = verify_ret_rva_table(data, tables_text, CALLER_TABLES_H, "kAllyNullHmCtrlRetRvas", 113, 0x19A5610) and ok
    ok = verify_ret_rva_table(data, tables_text, CALLER_TABLES_H, "kAllyDenyIsMainRetRvas", 120, 0x1B42DA0) and ok
    ok = verify_ret_rva_table(data, tables_text, CALLER_TABLES_H, "kAllyExternalAllowIsMainRetRvas", 20, 0x1B42DA0) and ok
    ok = verify_ret_rva_table(data, tables_text, CALLER_TABLES_H, "kViewFocusIsMainPlayerRetRvas", 3, 0x1B42DA0) and ok
    ok = verify_ret_rva_table(data, tables_text, CALLER_TABLES_H, "kViewFocusGetMainPlayerRetRvas", 6, 0x1B42010) and ok
    ok = verify_ret_rva_table(data, tables_text, CALLER_TABLES_H, "kAllyCtrlSaveRetRvas", 30, 0x1B8DBB0) and ok
    deny_rvas = parse_u32_array(tables_text, "kAllyDenyIsMainRetRvas", CALLER_TABLES_H)
    ext_allow_rvas = parse_u32_array(tables_text, "kAllyExternalAllowIsMainRetRvas", CALLER_TABLES_H)
    overlap = sorted(set(deny_rvas) & set(ext_allow_rvas))
    if overlap:
        print(f"[FAIL] Overlap between kAllyDenyIsMainRetRvas & kAllyExternalAllowIsMainRetRvas: {[hex(x) for x in overlap]}")
        ok = False
    else:
        print("[PASS] Disjoint check: kAllyDenyIsMainRetRvas & kAllyExternalAllowIsMainRetRvas (0 overlap)")

    # 9. Optional mhw.db exact function-start & function-size cross-check
    ok = verify_optional_mhw_db(DEFAULT_BIN, data) and ok

    print("\nALL CHECKS PASSED." if ok else "\nSOME CHECKS FAILED.")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
