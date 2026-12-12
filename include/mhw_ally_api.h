#ifndef MHW_ALLY_API_H_INCLUDED
#define MHW_ALLY_API_H_INCLUDED

/*
 * mhw_ally_api.h -- Pure-C11 ABI v1 for mhw_ally.dll
 *
 * Player-Equivalent Autonomous Ally & Input-Playback Runtime (MHW:I 15.23):
 *  - Zero C++ types or STL dependencies (strictly pure C11 / C++17 compatible).
 *  - Zero <windows.h> dependency unless MHW_ALLY_STANDALONE_LOADER is defined
 *    or Windows headers are already included prior to this header.
 *  - Win32 macro-safe identifiers (safe before or after <windows.h>).
 *  - Forward-compatible append-only structSize versioning on every struct/table.
 *  - Thread-safe observation snapshot & SRWLOCK-drained external input callback.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined(MHW_ALLY_STANDALONE_LOADER) && !defined(_WINBASE_) && !defined(_WINDOWS_)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define MHW_ALLY_MAGIC             0x594C4C41U /* 'ALLY' */
#define MHW_ALLY_API_VERSION       1U
#define MHW_ALLY_RUNTIME_BUILD     5U          /* v0.5.0 (multi-slot symmetric append-only v1) */
#define MHW_ALLY_DLL_NAME_A        "mhw_ally.dll"
#define MHW_ALLY_DLL_NAME_W        L"mhw_ally.dll"
#define MHW_ALLY_EXPORT_NAME       "MhwAlly_GetApi"

#define MHW_ALLY_MAX_LOCAL_SLOTS   4U          /* slot 0 = Host, slots 1..3 = Allies */
#define MHW_ALLY_MAX_MONSTERS      8U
#define MHW_ALLY_MAX_CUSTOM_POUCH  64U

#if defined(_MSC_VER)
#define MHW_ALLY_CALL   __fastcall
#define MHW_ALLY_INLINE static __inline
#elif defined(__cplusplus) || (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L)
#define MHW_ALLY_CALL
#define MHW_ALLY_INLINE static inline
#else
#define MHW_ALLY_CALL
#define MHW_ALLY_INLINE static
#endif

/* ---- Lifecycle & Control Modes (passed as int32_t / uint32_t across ABI) ---- */

typedef enum MhwAllyLifecycleState {
    kMhwAllyStateIdle           = 0,
    kMhwAllyStateLoadingTickets = 1,
    kMhwAllyStateWaitingInit    = 2,
    kMhwAllyStateActive         = 3
} MhwAllyLifecycleState;

typedef enum MhwAllyControlMode {
    kMhwAllyModeStandby   = 0,
    kMhwAllyModeBasicMove = 1,
    kMhwAllyModeMirror    = 2,
    kMhwAllyModeReplay    = 3,
    kMhwAllyModeGamepad   = 4
} MhwAllyControlMode;

/* ---- Scene Interaction Policy, Kind & Category Bitmask Constants ---- */

#define MHW_ALLY_INTERACT_POLICY_DEFAULT       0U /* Inherit persistent config & allow mask */
#define MHW_ALLY_INTERACT_POLICY_SUPPRESS_ALL  1U /* Skip scene interaction scanning this frame */
#define MHW_ALLY_INTERACT_POLICY_ALLOW_MASK    2U /* Allow only categories matching interactAllowMask */
#define MHW_ALLY_INTERACT_POLICY_PREFER_KIND   3U /* Prioritize interactTargetKind (filtered by allow mask) */

#define MHW_ALLY_INTERACT_KIND_NONE            0
#define MHW_ALLY_INTERACT_KIND_GATHER          1  /* Gathering points / slinger ammo nodes */
#define MHW_ALLY_INTERACT_KIND_WINGDRAKE       2  /* Field wingdrake hitching */
#define MHW_ALLY_INTERACT_KIND_CARVE           3  /* Monster body / severed tail carve */
#define MHW_ALLY_INTERACT_KIND_CAMP_WINGDRAKE  4  /* Camp transport wingdrake (uGm063 / uGm063_200) */
#define MHW_ALLY_INTERACT_KIND_WEDGE_BEETLE    5  /* Wedge beetle hook grapple */
#define MHW_ALLY_INTERACT_KIND_STAGE_GIMMICK   6  /* Stage gimmick / siege / trap interaction */

#define MHW_ALLY_INTERACT_MASK_GATHER          (1U << 0)
#define MHW_ALLY_INTERACT_MASK_SLINGER         (1U << 1)
#define MHW_ALLY_INTERACT_MASK_WINGDRAKE       (1U << 2)
#define MHW_ALLY_INTERACT_MASK_CARVE           (1U << 3)
#define MHW_ALLY_INTERACT_MASK_CAMP_WINGDRAKE  (1U << 4)
#define MHW_ALLY_INTERACT_MASK_WEDGE_BEETLE    (1U << 5)
#define MHW_ALLY_INTERACT_MASK_STAGE_GIMMICK   (1U << 6)
#define MHW_ALLY_INTERACT_MASK_DEFAULT_SAFE    0x0000007FU
#define MHW_ALLY_INTERACT_MASK_ALL             0xFFFFFFFFU

/* ---- Meal & Loadout Mode / Flag Constants ---- */

#define MHW_ALLY_MEAL_MODE_INHERIT_HOST        0U
#define MHW_ALLY_MEAL_MODE_CUSTOM              1U
#define MHW_ALLY_MEAL_MODE_NONE                2U

#define MHW_ALLY_FOOD_SKILL_NONE               (-1)
#define MHW_ALLY_FOOD_SKILL_FELYNE_MOXIE       0x27

#define MHW_ALLY_LOADOUT_MODE_CLONE_HOST       0U
#define MHW_ALLY_LOADOUT_MODE_HOST_MYSET       1U
#define MHW_ALLY_LOADOUT_MODE_CUSTOM_FIELDS    2U

#define MHW_ALLY_LOADOUT_FLAG_NONE             0U
#define MHW_ALLY_LOADOUT_FLAG_WEAPON           (1U << 0)
#define MHW_ALLY_LOADOUT_FLAG_ARMOR            (1U << 1)
#define MHW_ALLY_LOADOUT_FLAG_MANTLES          (1U << 2)
#define MHW_ALLY_LOADOUT_FLAG_CUSTOM_POUCH     (1U << 3)
#define MHW_ALLY_LOADOUT_FLAG_MEAL             (1U << 4)
#define MHW_ALLY_LOADOUT_FLAG_LAYERED_ARMOR    (1U << 5)
#define MHW_ALLY_LOADOUT_FLAG_LAYERED_SAVE_IDS (1U << 6) /* Interpret layeredArmorIds as cLayeredArmorGroup save IDs */

/* ---- Observation Flag & Sharpness Constants ---- */

#define MHW_ALLY_SELF_FLAG_DEAD                (1U << 0)
#define MHW_ALLY_SELF_FLAG_WEAPON_DRAWN        (1U << 1)
#define MHW_ALLY_SELF_FLAG_WINGDRAKE_RIDING    (1U << 2)
#define MHW_ALLY_SELF_FLAG_IN_COMBAT           (1U << 3)
#define MHW_ALLY_SELF_FLAG_AIMING              (1U << 4)
#define MHW_ALLY_SELF_FLAG_SHARPNESS_VALID     (1U << 5)
#define MHW_ALLY_SELF_FLAG_RANGED_BOWGUN       (1U << 6)
#define MHW_ALLY_SELF_FLAG_RANGED_BOW          (1U << 7)

#define MHW_ALLY_MONSTER_FLAG_DEAD             (1U << 0)
#define MHW_ALLY_MONSTER_FLAG_ENRAGED          (1U << 1)
#define MHW_ALLY_MONSTER_FLAG_DOWNED           (1U << 2)
#define MHW_ALLY_MONSTER_FLAG_STAGGERED        (1U << 3)
#define MHW_ALLY_MONSTER_FLAG_FLYING           (1U << 4)
#define MHW_ALLY_MONSTER_FLAG_MOUNTED          (1U << 5)
#define MHW_ALLY_MONSTER_FLAG_LARGE            (1U << 6)
#define MHW_ALLY_MONSTER_FLAG_CAPTURED         (1U << 7)

#define MHW_ALLY_SHARPNESS_RED                 0U
#define MHW_ALLY_SHARPNESS_ORANGE              1U
#define MHW_ALLY_SHARPNESS_YELLOW              2U
#define MHW_ALLY_SHARPNESS_GREEN               3U
#define MHW_ALLY_SHARPNESS_BLUE                4U
#define MHW_ALLY_SHARPNESS_WHITE               5U
#define MHW_ALLY_SHARPNESS_PURPLE              6U
#define MHW_ALLY_SHARPNESS_NONE                0xFFU

/* ---- Recorder State Constants ---- */

#define MHW_ALLY_RECORDER_IDLE                 0U
#define MHW_ALLY_RECORDER_RECORDING            1U
#define MHW_ALLY_RECORDER_REPLAYING            2U

#pragma pack(push, 8)

/* ---- Per-Frame External Input ---- */

typedef struct MhwAllyFrameInput {
    uint32_t structSize;            /* Must be sizeof(MhwAllyFrameInput) */
    uint32_t reserved0;

    uint64_t vpadBits;              /* Raw engine vPad 64-bit button mask */
    float    lx;                    /* Left stick X [-1, 1] */
    float    ly;                    /* Left stick Y [-1, 1] */
    float    rx;                    /* Right stick X [-1, 1] */
    float    ry;                    /* Right stick Y [-1, 1] */

    uint8_t  camRel;                /* 0 = character/world basis, 1 = camera-relative stick */
    uint8_t  menuBlock9f1;          /* 0 = normal, 1 = block menu input (+0x9F1) */
    uint8_t  allowCtrl9f2;          /* 1 = allow player control (+0x9F2) */
    uint8_t  menuBlock4baa;         /* 0 = normal (+0x4BAA) */
    uint8_t  menu9f8;               /* 0 = normal (+0x9F8) */
    uint8_t  hasVirtualCam;         /* 1 = use virtualCamYaw/Pitch for camRel & aim fallback */
    uint8_t  hasExplicitAim;        /* 1 = use aimOrigin/aimDir/(optional reticlePos) */
    uint8_t  useEngineAimRaycast;   /* 1 = run real uPlayer+0x12700 sCollision raycast */

    float    virtualCamYaw;         /* Radians: 0 = +Z, +pi/2 = +X */
    float    virtualCamPitch;       /* Radians */

    float    aimOrigin[3];          /* World-space ray origin (cm) */
    float    aimDir[3];             /* Unit world-space aim direction */
    float    reticlePos[3];         /* Explicit reticle point (all-zero = auto raycast) */

    uint8_t  mashTrigger;           /* 1 = pulse mash-out / gacha escape */
    uint8_t  autoSheatheEnabled;    /* 1 = enable auto-sheathe timer */
    uint8_t  reqItemFromShortcut;   /* 1 = request item via shortcut flag (+0x138D) */
    uint8_t  reqCoatingDirectEquip; /* 1 = also direct-apply Bow coating (+0x23C8) */
    int8_t   reqSpecialAmmo;        /* -1 = unchanged, 0 = unload, 1 = load special ammo */
    uint8_t  interactPolicy;        /* MHW_ALLY_INTERACT_POLICY_* (0 = inherit config) */
    uint8_t  interactTargetKind;    /* MHW_ALLY_INTERACT_KIND_* (when policy == PREFER_KIND) */
    uint8_t  reqGestureSubflag;     /* Pose/gesture sub-variant flag (uPlayer+0x13CCC) */

    uint32_t interactAllowMask;     /* MHW_ALLY_INTERACT_MASK_* (0xFFFFFFFFU = all/inherit) */
    uint32_t reqItemId;             /* 0 = none */
    int32_t  reqGestureId;          /* < 0 = none */
    uint32_t reqAmmoItemId;         /* 0 = keep current / auto-select */
    int32_t  reqCoatingCursor;      /* -2 = unchanged, -1 = clear, 0..5 = coating index */
    int32_t  reqCraftRecipeId;      /* < 0 = none; >= 0 = rItemMake recipe index */
    uint32_t reqCraftResultItemId;  /* 0 = none; used when reqCraftRecipeId < 0 */
    int32_t  reqCraftCount;         /* 0 = none, > 0 = exact crafts, < 0 = craft all */
    uint32_t reserved1;
} MhwAllyFrameInput;

/* ---- Independent Control Profile (Shadow Save Isolation) ---- */

typedef struct MhwAllyControlProfile {
    uint32_t structSize;        /* Must be sizeof(MhwAllyControlProfile) */
    uint8_t  overrideEnabled;   /* 0 = inherit Host save, 1 = isolate Ally via shadow save */
    uint8_t  r1Shortcut;        /* save+0x1403DA: 0 = on, 1 = off */
    uint8_t  slingerAimReticle; /* save+0x1403DB: 1 = reticle flag 0x1261C|=0x40, else 0x12628|=0x1000000 */
    uint8_t  rStickCam;         /* save+0x1403DD: 3 = on */
    uint8_t  dashControl;       /* save+0x1403DE: 0 = R1+L3, 1 = R1 only, 2 = L3 only */
    uint8_t  targetCam;         /* save+0x1403E1: 0 = off, 1/2 = Target/Focus cam */
    uint8_t  actionStartFacing; /* save+0x1403EB: 0 = Char dir, 1 = Cam dir */
    uint8_t  slingerAimAssist;  /* save+0x1403EE: 0 = on, 1 = off */
    uint8_t  autoSheathe;       /* save+0x1403F0: 0 = Auto, 1 = Manual */
    uint8_t  directionalType;   /* save+0x1403F1: 0 = Type 1 (Camera), 1 = Type 2 (Character) */
    uint8_t  meleeAimToggle;    /* save+0x140430: 0 = Hold, 1 = Toggle */
    uint8_t  rangedAimToggle;   /* save+0x140431: 0 = Hold, 1 = Toggle */
    uint32_t reserved[4];
} MhwAllyControlProfile;

/* ---- Canteen Meal & Independent Loadout Specification ---- */

typedef struct MhwAllyMealSpec {
    uint32_t structSize;        /* Must be sizeof(MhwAllyMealSpec) */
    uint32_t mealMode;          /* MHW_ALLY_MEAL_MODE_* (0=InheritHost, 1=Custom, 2=None) */
    uint8_t  reapplyOnRevive;   /* 1 = re-apply meal buffs on auto-revive */
    uint8_t  hpLevel;           /* 0..5 -> +0..+50 HP */
    uint8_t  stamLevel;         /* 0..2 -> +0/+25/+50 Stamina */
    uint8_t  atkLevel;          /* 0..3 -> None/S/M/L */
    uint8_t  elemResLevel;      /* 0..3 -> None/S/M/L */
    uint8_t  defLevel;          /* 0..3 -> None/S/M/L */
    uint8_t  pad0[2];
    int32_t  foodSkills[3];     /* -1 = none, 0x27 = Felyne Moxie */
    uint32_t reserved0;
} MhwAllyMealSpec;

typedef struct MhwAllyPouchItem {
    uint32_t itemId;
    int32_t  count;
} MhwAllyPouchItem;

typedef struct MhwAllyLoadoutSpec {
    uint32_t         structSize;            /* Must be sizeof(MhwAllyLoadoutSpec) */
    uint32_t         loadoutMode;           /* MHW_ALLY_LOADOUT_MODE_* (0=CloneHost, 1=HostMySet, 2=CustomFields) */
    int32_t          hostMySetIndex;        /* Used when loadoutMode == HOST_MYSET */
    uint32_t         flags;                 /* MHW_ALLY_LOADOUT_FLAG_* bitmask */

    /* Weapon fields (applied when MHW_ALLY_LOADOUT_FLAG_WEAPON is set in CustomFields mode) */
    uint32_t         wpType;                /* 0..13 */
    uint32_t         wpId;
    int32_t          wpDecos[3];            /* -1 = empty */
    uint32_t         wpCustomMods[5];       /* Bowgun 5 mods OR IG [0]=kinsectId, [1]=kinsectElemLvl */
    uint32_t         hrAugments[3];
    uint8_t          mrAugmentLevels[8];
    uint8_t          customUpgradeSteps[12];
    uint32_t         safiSetSkillId;
    uint16_t         safiAwakenings[6];
    int32_t          layeredWpBase;         /* -1 = unchanged/none */
    int32_t          layeredWpParts;        /* -1 = unchanged/none */
    int32_t          pendantId;             /* -1 = unchanged/none */
    uint32_t         armorAugmentMask;

    /* Armor & Charm fields (indices 0..4 = Head..Legs, 5 = Charm; 0xFFFFFFFFU = naked) */
    uint32_t         armorIds[6];
    uint32_t         layeredArmorIds[6];    /* 3D armor model IDs (or save IDs if LAYERED_SAVE_IDS set; 0xFFFFFFFFU = none) */
    int32_t          armorDecos[6][3];      /* -1 = empty */
    uint32_t         armorLevels[6];

    /* Specialized Tools / Mantles */
    int32_t          mantleIds[2];          /* -1 = none */
    int32_t          mantleDecos[2][3];     /* -1 = empty */
    uint8_t          mantleIsPlus[2];
    uint8_t          pad0[2];

    /* Optional Custom Virtual Pouch (applied when MHW_ALLY_LOADOUT_FLAG_CUSTOM_POUCH is set) */
    uint32_t         customPouchCount;      /* 0..MHW_ALLY_MAX_CUSTOM_POUCH */
    MhwAllyPouchItem customPouch[MHW_ALLY_MAX_CUSTOM_POUCH];

    /* Canteen Meal Configuration */
    MhwAllyMealSpec  meal;
    uint32_t         reserved[4];
} MhwAllyLoadoutSpec;

/* ---- Thread-Safe Observation Snapshot ---- */

typedef struct MhwAllySelfObs {
    uint32_t structSize;            /* Must be sizeof(MhwAllySelfObs) */
    uint32_t flags;                 /* MHW_ALLY_SELF_FLAG_* */

    float    hp;
    float    maxHp;
    float    stamina;
    float    baseMaxStamina;
    float    runtimeMaxStamina;
    float    actionTimeSec;

    float    pos[3];
    float    quat[4];
    float    forward[3];

    int32_t  actionSet;
    int32_t  actionId;
    float    motionFrame;
    float    motionFrameMax;
    float    normalizedTime;        /* Clamped [0.0f, 1.0f] */

    int32_t  weaponType;            /* 0..13, -1 if none */
    int32_t  sharpnessCur;          /* Melee sharpness value */
    int32_t  sharpnessMax;          /* Melee max sharpness (Handicraft/Safi aware) */
    uint32_t sharpnessLevel;        /* MHW_ALLY_SHARPNESS_* (0..6, 0xFF if ranged) */

    int32_t  equippedMantleIds[2];  /* -1 if empty */
    uint8_t  equippedMantlePlus[2];
    uint8_t  pad0[2];
    int32_t  activeMantleId;        /* 0..19 if active, -1 if none */
    float    activeMantleTimer;     /* Remaining active duration (sec) */
    float    activeMantleMaxTimer;  /* Max active duration (sec) */
    float    mantleCooldown[2];     /* Remaining cooldown (sec) for equipped slots 0/1 */

    uint32_t slingerId;             /* < 0x1E valid, 0x1E empty */
    uint32_t slingerCount;

    /* Bowgun (weaponType == 12 HBG / 13 LBG) */
    uint32_t bowgunAmmoItemId;
    uint32_t bowgunAmmoSlotIdx;     /* 0..0x28, 0xFF if none */
    int32_t  bowgunMagLoaded;
    int32_t  bowgunPouchReserve;
    int32_t  bowgunMagCapacity;
    int32_t  bowgunSpecialType;     /* HBG: 1 = Wyvernheart, else Wyvernsnipe */
    float    bowgunSpecialGauge;    /* HBG Wyvernheart gauge or LBG Wyvernblast recharge */
    int32_t  bowgunSpecialStock;    /* HBG Snipe stock or LBG Wyvernblast count */
    uint8_t  bowgunSpecialActive;   /* 1 = special ammo mode active */
    uint8_t  pad1[3];

    /* Bow (weaponType == 11) */
    int32_t  bowActiveCoatingIdx;      /* -1 none, 0..5 */
    uint32_t bowSelectedCoatingItemId; /* 0 none, 0xAD..0xB4 */
    int32_t  bowChargeLevel;
    int32_t  bowChargeMax;

    /* Combat & Flags */
    uint32_t specialFlags0;         /* uPlayer + 0x8938 */
    uint32_t specialFlags1;         /* uPlayer + 0x893C */
    uint32_t combatTargetCount;     /* Active large monsters targeting ally */
    int32_t  lastInteractKind;      /* MHW_ALLY_INTERACT_KIND_* */
} MhwAllySelfObs;

typedef struct MhwAllyMonsterObs {
    uint32_t structSize;            /* Must be sizeof(MhwAllyMonsterObs) */
    uint32_t flags;                 /* MHW_ALLY_MONSTER_FLAG_* */

    uint64_t enemyHandle;           /* Opaque runtime identity handle; do NOT dereference */
    int32_t  monsterId;             /* Monster ID */
    int32_t  subId;                 /* Sub-species / unique ID */

    float    hp;
    float    maxHp;
    float    distanceToAlly;        /* 3D distance in cm */
    float    enrageRemainingSec;    /* Remaining enrage seconds (> 0 when enraged) */

    float    pos[3];
    float    quat[4];
    float    forward[3];

    int32_t  actionSet;
    int32_t  actionId;
    float    motionFrame;
    float    motionFrameMax;

    uint32_t actionFlags68;         /* Raw cEmAction + 0x68 category flags */
    uint32_t conditionActiveMask;   /* Bit i = uEnemy::isConditionActive(em, i), i = 0..24 */
} MhwAllyMonsterObs;

typedef struct MhwAllyObservation {
    uint32_t          structSize;   /* Must be sizeof(MhwAllyObservation) */
    uint32_t          valid;        /* 1 when Ally is active & snapshot populated */
    uint64_t          frameSeq;     /* Monotonic snapshot sequence number */
    float             simTimeSec;   /* Elapsed active simulation time (sec) */
    float             dtSec;        /* Last frame delta time (sec) */
    int32_t           areaId;       /* Current stage area ID (-1 if unknown) */
    uint32_t          controlMode;  /* MhwAllyControlMode */
    MhwAllySelfObs    self;
    uint32_t          monsterCount; /* 0..MHW_ALLY_MAX_MONSTERS */
    uint32_t          reserved0;
    MhwAllyMonsterObs monsters[MHW_ALLY_MAX_MONSTERS];
} MhwAllyObservation;

/* ---- Input Recorder / Replayer Telemetry ---- */

typedef struct MhwAllyRecorderStatus {
    uint32_t structSize;        /* Must be sizeof(MhwAllyRecorderStatus) */
    uint32_t state;             /* MHW_ALLY_RECORDER_* (0=Idle, 1=Recording, 2=Replaying) */
    uint32_t sampleCount;
    uint32_t cursorIndex;
    float    elapsedSec;
    float    totalDurationSec;
    float    playbackSpeed;
    uint8_t  loopEnabled;
    uint8_t  alignStartPos;
    uint8_t  pad0[2];
    int32_t  recordedWpType;
    int32_t  recordedAreaId;
} MhwAllyRecorderStatus;

/* ---- External Input Callback ---- */

typedef void (MHW_ALLY_CALL *MhwAllyInputCallbackFn)(
    const MhwAllyObservation* obs,
    MhwAllyFrameInput* outInput,
    void* userData);

/* ---- Root API Table (ABI v1) ---- */

typedef struct MhwAllyApiV1 {
    uint32_t magic;         /* MHW_ALLY_MAGIC ('ALLY') */
    uint32_t abiVersion;    /* MHW_ALLY_API_VERSION (1U) */
    uint32_t structSize;    /* sizeof(MhwAllyApiV1) */
    uint32_t runtimeBuild;  /* MHW_ALLY_RUNTIME_BUILD (4U) */

    /* Lifecycle & Control Mode */
    int32_t  (MHW_ALLY_CALL *GetLifecycleState)(void);
    void     (MHW_ALLY_CALL *RequestSpawn)(void);
    void     (MHW_ALLY_CALL *RequestDespawn)(void);
    void     (MHW_ALLY_CALL *RequestTeleportToHost)(void);
    void     (MHW_ALLY_CALL *RequestRefillPouch)(void);
    bool     (MHW_ALLY_CALL *SetControlMode)(int32_t mode);
    int32_t  (MHW_ALLY_CALL *GetControlMode)(void);

    /* Scene Interaction Policy (persistent config) */
    bool     (MHW_ALLY_CALL *SetInteractPolicy)(bool enableSceneInteract, uint32_t allowMask, bool enableFarcasterWarp);
    bool     (MHW_ALLY_CALL *GetInteractPolicy)(bool* outEnableSceneInteract, uint32_t* outAllowMask, bool* outEnableFarcasterWarp);

    /* External Input Callback (SRWLOCK-drained on NULL/replace for safe DLL unload) */
    bool     (MHW_ALLY_CALL *SetInputCallback)(MhwAllyInputCallbackFn fn, void* userData);
    bool     (MHW_ALLY_CALL *HasExternalInput)(void);

    /* Thread-Safe Observation Snapshot (callable from any thread) */
    bool     (MHW_ALLY_CALL *GetObservation)(MhwAllyObservation* outObs);

    /* Independent Control Profile (Shadow Save Isolation) */
    bool     (MHW_ALLY_CALL *SetControlProfile)(const MhwAllyControlProfile* profile);
    bool     (MHW_ALLY_CALL *GetControlProfile)(MhwAllyControlProfile* outProfile);

    /* Independent Loadout & Canteen Meal Specification */
    bool     (MHW_ALLY_CALL *SetLoadoutSpec)(const MhwAllyLoadoutSpec* spec);
    bool     (MHW_ALLY_CALL *GetLoadoutSpec)(MhwAllyLoadoutSpec* outSpec);
    void     (MHW_ALLY_CALL *ClearLoadoutSpec)(void);
    bool     (MHW_ALLY_CALL *ApplyMealNow)(void);

    /* Virtual Pouch & Independent Crafting */
    uint32_t (MHW_ALLY_CALL *GetPouchItemCount)(uint32_t itemId);
    int32_t  (MHW_ALLY_CALL *ModifyPouchItem)(uint32_t itemId, int32_t delta, uint32_t* outStatus);
    int32_t  (MHW_ALLY_CALL *CraftByRecipe)(uint32_t recipeIdx, int32_t count);
    int32_t  (MHW_ALLY_CALL *CraftByResultItem)(uint32_t resultItemId, int32_t count);

    /* Input Recorder & FPS-Agnostic Replayer (.mha) */
    bool     (MHW_ALLY_CALL *StartRecording)(void);
    bool     (MHW_ALLY_CALL *StopRecording)(void);
    bool     (MHW_ALLY_CALL *StartReplay)(bool loop, float speed, bool alignStartPos);
    void     (MHW_ALLY_CALL *StopReplay)(void);
    bool     (MHW_ALLY_CALL *SaveRecording)(const char* nameOrPathUtf8);
    bool     (MHW_ALLY_CALL *LoadRecording)(const char* nameOrPathUtf8);
    bool     (MHW_ALLY_CALL *GetRecorderStatus)(MhwAllyRecorderStatus* outStatus);

    /* Clean Pre-Unload Teardown */
    void     (MHW_ALLY_CALL *Shutdown)(void);

    /* ---- Build 5+ Multi-Slot Extensions (slotId: 1..3 for Allies, 0..3 for Observation/Pouch) ---- */
    int32_t  (MHW_ALLY_CALL *GetSlotLifecycleState)(uint32_t slotId);
    bool     (MHW_ALLY_CALL *RequestSlotSpawn)(uint32_t slotId);
    bool     (MHW_ALLY_CALL *RequestSlotDespawn)(uint32_t slotId);
    bool     (MHW_ALLY_CALL *RequestSlotTeleportToHost)(uint32_t slotId);
    bool     (MHW_ALLY_CALL *RequestSlotRefillPouch)(uint32_t slotId);
    bool     (MHW_ALLY_CALL *SetSlotControlMode)(uint32_t slotId, int32_t mode);
    int32_t  (MHW_ALLY_CALL *GetSlotControlMode)(uint32_t slotId);
    bool     (MHW_ALLY_CALL *SetSlotInputCallback)(uint32_t slotId, MhwAllyInputCallbackFn fn, void* userData);
    bool     (MHW_ALLY_CALL *HasSlotExternalInput)(uint32_t slotId);
    bool     (MHW_ALLY_CALL *GetSlotObservation)(uint32_t slotId, MhwAllyObservation* outObs);
    bool     (MHW_ALLY_CALL *SetSlotControlProfile)(uint32_t slotId, const MhwAllyControlProfile* profile);
    bool     (MHW_ALLY_CALL *GetSlotControlProfile)(uint32_t slotId, MhwAllyControlProfile* outProfile);
    bool     (MHW_ALLY_CALL *SetSlotLoadoutSpec)(uint32_t slotId, const MhwAllyLoadoutSpec* spec);
    bool     (MHW_ALLY_CALL *GetSlotLoadoutSpec)(uint32_t slotId, MhwAllyLoadoutSpec* outSpec);
    bool     (MHW_ALLY_CALL *ClearSlotLoadoutSpec)(uint32_t slotId);
    bool     (MHW_ALLY_CALL *ApplySlotMealNow)(uint32_t slotId);
    uint32_t (MHW_ALLY_CALL *GetSlotPouchItemCount)(uint32_t slotId, uint32_t itemId);
    int32_t  (MHW_ALLY_CALL *ModifySlotPouchItem)(uint32_t slotId, uint32_t itemId, int32_t delta, uint32_t* outStatus);
    int32_t  (MHW_ALLY_CALL *CraftSlotByRecipe)(uint32_t slotId, uint32_t recipeIdx, int32_t count);
    int32_t  (MHW_ALLY_CALL *CraftSlotByResultItem)(uint32_t slotId, uint32_t resultItemId, int32_t count);
    bool     (MHW_ALLY_CALL *StartSlotReplay)(uint32_t slotId, bool loop, float speed, bool alignStartPos);
    bool     (MHW_ALLY_CALL *StopSlotReplay)(uint32_t slotId);
    bool     (MHW_ALLY_CALL *GetSlotRecorderStatus)(uint32_t slotId, MhwAllyRecorderStatus* outStatus);
} MhwAllyApiV1;

#pragma pack(pop)

typedef const MhwAllyApiV1* (MHW_ALLY_CALL *MhwAllyGetApiFn)(uint32_t abiVersion);

/* ---- Unconditional Pure-C Initializer, Validation & Acquisition Helpers ---- */

MHW_ALLY_INLINE void MhwAlly_ZeroBytes(void* dst, size_t size) {
    uint8_t* p = (uint8_t*)dst;
    size_t i;
    for (i = 0; i < size; ++i) {
        p[i] = 0U;
    }
}

MHW_ALLY_INLINE void MhwAlly_InitFrameInput(MhwAllyFrameInput* outInput) {
    if (!outInput) {
        return;
    }
    MhwAlly_ZeroBytes(outInput, sizeof(*outInput));
    outInput->structSize          = (uint32_t)sizeof(*outInput);
    outInput->allowCtrl9f2        = 1U;
    outInput->useEngineAimRaycast = 1U;
    outInput->aimDir[2]           = 1.0f;
    outInput->reqSpecialAmmo      = -1;
    outInput->interactPolicy      = (uint8_t)MHW_ALLY_INTERACT_POLICY_DEFAULT;
    outInput->interactTargetKind  = (uint8_t)MHW_ALLY_INTERACT_KIND_NONE;
    outInput->interactAllowMask   = MHW_ALLY_INTERACT_MASK_ALL;
    outInput->reqGestureId        = -1;
    outInput->reqCoatingCursor    = -2;
    outInput->reqCraftRecipeId    = -1;
}

MHW_ALLY_INLINE void MhwAlly_InitControlProfile(MhwAllyControlProfile* outProfile) {
    if (!outProfile) {
        return;
    }
    MhwAlly_ZeroBytes(outProfile, sizeof(*outProfile));
    outProfile->structSize        = (uint32_t)sizeof(*outProfile);
    outProfile->overrideEnabled   = 0U;
    outProfile->r1Shortcut        = 0U;
    outProfile->slingerAimReticle = 0U;
    outProfile->rStickCam         = 3U;
    outProfile->dashControl       = 0U;
    outProfile->targetCam         = 0U;
    outProfile->actionStartFacing = 0U;
    outProfile->slingerAimAssist  = 0U;
    outProfile->autoSheathe       = 1U;
    outProfile->directionalType   = 0U;
    outProfile->meleeAimToggle    = 0U;
    outProfile->rangedAimToggle   = 0U;
}

MHW_ALLY_INLINE void MhwAlly_InitMealSpec(MhwAllyMealSpec* outMeal) {
    if (!outMeal) {
        return;
    }
    MhwAlly_ZeroBytes(outMeal, sizeof(*outMeal));
    outMeal->structSize      = (uint32_t)sizeof(*outMeal);
    outMeal->mealMode        = MHW_ALLY_MEAL_MODE_INHERIT_HOST;
    outMeal->reapplyOnRevive = 1U;
    outMeal->foodSkills[0]   = MHW_ALLY_FOOD_SKILL_NONE;
    outMeal->foodSkills[1]   = MHW_ALLY_FOOD_SKILL_NONE;
    outMeal->foodSkills[2]   = MHW_ALLY_FOOD_SKILL_NONE;
}

MHW_ALLY_INLINE void MhwAlly_InitLoadoutSpec(MhwAllyLoadoutSpec* outSpec) {
    size_t i;
    size_t j;
    if (!outSpec) {
        return;
    }
    MhwAlly_ZeroBytes(outSpec, sizeof(*outSpec));
    outSpec->structSize     = (uint32_t)sizeof(*outSpec);
    outSpec->loadoutMode    = MHW_ALLY_LOADOUT_MODE_CLONE_HOST;
    outSpec->hostMySetIndex = 0;
    outSpec->flags          = MHW_ALLY_LOADOUT_FLAG_NONE;
    for (i = 0; i < 3U; ++i) {
        outSpec->wpDecos[i] = -1;
    }
    outSpec->layeredWpBase  = -1;
    outSpec->layeredWpParts = -1;
    outSpec->pendantId      = -1;
    for (i = 0; i < 6U; ++i) {
        outSpec->armorIds[i]        = 0xFFFFFFFFU;
        outSpec->layeredArmorIds[i] = 0xFFFFFFFFU;
        for (j = 0; j < 3U; ++j) {
            outSpec->armorDecos[i][j] = -1;
        }
    }
    for (i = 0; i < 2U; ++i) {
        outSpec->mantleIds[i] = -1;
        for (j = 0; j < 3U; ++j) {
            outSpec->mantleDecos[i][j] = -1;
        }
    }
    MhwAlly_InitMealSpec(&outSpec->meal);
}

MHW_ALLY_INLINE bool MhwAlly_ValidateApi(const MhwAllyApiV1* api) {
    if (!api) {
        return false;
    }
    if (api->magic != MHW_ALLY_MAGIC) {
        return false;
    }
    if (api->abiVersion != MHW_ALLY_API_VERSION) {
        return false;
    }
    if (api->structSize < (uint32_t)offsetof(MhwAllyApiV1, GetSlotLifecycleState)) {
        return false;
    }
    if (!api->GetLifecycleState ||
        !api->RequestSpawn ||
        !api->RequestDespawn ||
        !api->RequestTeleportToHost ||
        !api->RequestRefillPouch ||
        !api->SetControlMode ||
        !api->GetControlMode ||
        !api->SetInteractPolicy ||
        !api->GetInteractPolicy ||
        !api->SetInputCallback ||
        !api->HasExternalInput ||
        !api->GetObservation ||
        !api->SetControlProfile ||
        !api->GetControlProfile ||
        !api->SetLoadoutSpec ||
        !api->GetLoadoutSpec ||
        !api->ClearLoadoutSpec ||
        !api->ApplyMealNow ||
        !api->GetPouchItemCount ||
        !api->ModifyPouchItem ||
        !api->CraftByRecipe ||
        !api->CraftByResultItem ||
        !api->StartRecording ||
        !api->StopRecording ||
        !api->StartReplay ||
        !api->StopReplay ||
        !api->SaveRecording ||
        !api->LoadRecording ||
        !api->GetRecorderStatus ||
        !api->Shutdown) {
        return false;
    }
    return true;
}

MHW_ALLY_INLINE const MhwAllyApiV1* MhwAlly_TryAcquireFromProc(MhwAllyGetApiFn getApiFn) {
    const MhwAllyApiV1* api;
    if (!getApiFn) {
        return NULL;
    }
    api = getApiFn(MHW_ALLY_API_VERSION);
    return MhwAlly_ValidateApi(api) ? api : NULL;
}

#if defined(_WINBASE_) || defined(_WINDOWS_) || defined(MHW_ALLY_STANDALONE_LOADER)
MHW_ALLY_INLINE const MhwAllyApiV1* MhwAlly_TryAcquire(void) {
    HMODULE mod = GetModuleHandleW(MHW_ALLY_DLL_NAME_W);
    MhwAllyGetApiFn fn;
    if (!mod) {
        return NULL;
    }
    fn = (MhwAllyGetApiFn)GetProcAddress(mod, MHW_ALLY_EXPORT_NAME);
    return MhwAlly_TryAcquireFromProc(fn);
}
#endif

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* MHW_ALLY_API_H_INCLUDED */
