#pragma once
#include "PHBattleModel.h"
#include "PHOrbHealing.h"
#include "PHOrbAttack.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { PHOrbMaxCells = 42, PHOrbMaxSteps = 48, PHOrbInputBytes = 2672, PHOrbMaxGoals = 6 };
enum {
    PHOrbFlagBlindTouch = 0x4, PHOrbFlagEffectFresh = 0x8, PHOrbFlagLocked = 0x800, PHOrbFlagBlind = 0x1000,
    PHOrbFlagStartDim = 0x2000, PHOrbFlagTape = 0x4000, PHOrbFlagCombo = 0x8000,
    PHOrbFlagBlindFresh = 0x10000, PHOrbFlagNail = 0x20000, PHOrbFlagThorn = 0x80000,
    PHOrbKnownFlags = PHOrbFlagBlindTouch | PHOrbFlagEffectFresh | PHOrbFlagLocked | PHOrbFlagBlind | PHOrbFlagStartDim |
        PHOrbFlagTape | PHOrbFlagCombo | PHOrbFlagBlindFresh | PHOrbFlagNail | PHOrbFlagThorn
};
enum { PHOrbBasicTypes = 6, PHOrbJammer = 6, PHOrbPoison = 7, PHOrbMortalPoison = 8, PHOrbBomb = 9, PHOrbTypes = 10 };

typedef enum {
    PHOrbGoalCombo, PHOrbGoalColors, PHOrbGoalMatch, PHOrbGoalL,
    PHOrbGoalCross, PHOrbGoalT, PHOrbGoalSquare, PHOrbGoalRow,
    PHOrbGoalColumn, PHOrbGoalFour, PHOrbGoalExact, PHOrbGoalPureColumn
} PHOrbGoalKind;

// Each goal is a conjunction. Colors is a six-bit fire/water/wood/light/dark/
// heart mask. Count means combos, distinct colors, or separate matching groups.
// Length is used by Match (at least this many orbs) and Exact (exactly this
// many actually removed orbs in one group, first wave by default).
typedef struct { uint8_t kind, colors, count, length; } PHOrbGoal;
typedef struct {
    uint8_t count; PHOrbGoal items[PHOrbMaxGoals];
    bool comboFirstWave; // Internal enemy policy; never serialized as a saved goal.
    bool bonusFirstWave; // A column used as first-removal bonus evidence must be an isolated column.
    bool firstWaveHearts; // The ordinary heart-match goal supplies a release HP lower bound.
    uint8_t minimumFirstWaveCombos;
} PHOrbGoalSet;

static inline bool PHOrbIsStrictColumn(const PHOrbGoalSet *goals, unsigned kind) {
    return kind == PHOrbGoalPureColumn || (kind == PHOrbGoalColumn && goals->bonusFirstWave);
}

static inline unsigned PHOrbGoalGroupLength(const PHOrbGoal *goal, unsigned width, unsigned height) {
    switch (goal->kind) {
        case PHOrbGoalMatch: case PHOrbGoalExact: return goal->length;
        case PHOrbGoalFour: return 4;
        case PHOrbGoalL: case PHOrbGoalCross: case PHOrbGoalT: return 5;
        case PHOrbGoalSquare: return 9;
        case PHOrbGoalRow: return width;
        case PHOrbGoalColumn: case PHOrbGoalPureColumn: return height;
        default: return 0;
    }
}

static inline bool PHOrbGoalNeedsFirstWaveHearts(const PHOrbGoalSet *goals, const PHOrbGoal *goal) {
    return goals->firstWaveHearts && goal->kind == PHOrbGoalMatch && goal->colors == 32;
}

typedef struct {
    uint32_t hp, maximumHP, pendingDamage;
    bool known;
} PHOrbThornState;

typedef struct {
    uint8_t combos, erased, goalHits[PHOrbMaxGoals], matchedGoals;
    uint8_t firstWaveCombos, resolvedAttackColors;
    uint8_t firstWaveColors, firstWaveFours, resolvedFours, firstWaveFourColors;
    uint8_t recoveredColors, recoveryHeartFours;
    uint8_t attackFourColors; // Effective attack fours guaranteed across phases, including a proved post-clear cascade.
    bool unmatchableRecovered; // Predicted, never a native receipt.
    bool fixedBoardSatisfied; // All exact phase-specific fixed-stage constraints.
    uint8_t rowGroups[6], squareGroups[6], linkGroups[6], largestGroups[6]; // First removal in every mode; not native score receipts.
    int32_t activityValue; // Configured search heuristic, never a predicted match score.
    uint8_t retainedAfterConversion[6]; // Preparation only; excludes all existing-orb cascades and new drops.
    bool preparationReady;
    uint8_t poisonErased, unmatchedBombs, heartFours;
    uint8_t heartMatches; // Valid first-removal heart groups, excluding cascades.
    uint8_t firstWaveHeartOrbs;
    uint16_t heartRecoveryUnits; // 16x ordinary heart/Combo factor; no RCV, enhancement or survival claim.
    bool goalsMet, hazardsSafe;
    uint8_t mortalPoisonErased; // Subset of poisonErased; maxima are independent across spinner phases.
    uint8_t remainingHazards; // Maximum jammers and poisons left after existing-orb cascades. Bombs use the first removal.
    uint32_t healingEstimate, healingProgress, healingTarget; // First wave preference; never safety/goal evidence.
    uint32_t attackShapeValue; // Effective-awakening heuristic, never native damage.
    double attackBaseline; // Per-member first-wave baseline; excludes final-damage modifiers.
    double attackUntimedBaseline, masterAttackBaseline; // Layout-only cache values, before route timing.
    uint16_t masterAwakenings, masterFollowUpBasisPoints;
    uint8_t masterColors; // MINIMUM attacking color count across phases, including existing-orb cascades.
    uint32_t masterRequiredFrames;
    uint16_t masterLimitFrames;
    bool masterTimingKnown, masterActive; // Predictions, never native activation/damage receipts.
    bool minimalRoute, attackPreference, attackBaselineKnown;
    // Explicit cascade shape policy only. These are predicted existing-orb
    // matches, never new drops or first-removal recovery/healing evidence.
    uint8_t cascadeGoalHits[PHOrbMaxGoals], cascadeWaves;
    bool cascadeShapes;
} PHOrbEvaluation;

// Top row first. Coordinates belong to cells; tokens and orb data move.
typedef struct {
    uint8_t width, height, types[PHOrbMaxCells];
    uint32_t flags[PHOrbMaxCells], enhancement[PHOrbMaxCells];
    uintptr_t tokens[PHOrbMaxCells];
    int16_t x[PHOrbMaxCells], y[PHOrbMaxCells];
    uint8_t blindTurns[PHOrbMaxCells], thornDamage[PHOrbMaxCells];
    // Cell-anchored restrictions never move with tokens. Start is one-based;
    // zero means unrestricted. minErase zero means the default of three.
    uint64_t spinnerMask, tapeMask, cloudMask;
    uint16_t spinnerColors, unmatchableColors;
    uint8_t fixedStart, minErase, minMatch;
} PHOrbBoard;

enum {
    PHOrbEnemyDamageAbsorb = 1, PHOrbEnemyAttributeAbsorb = 2,
    PHOrbEnemyDamageVoid = 4, PHOrbEnemyComboAbsorb = 8,
    PHOrbMaxSkillRules = 12, PHOrbMaxSkillGroups = 6
};

enum {
    PHOrbObstacleUnmatchable = 1, PHOrbObstacleBoardEffect = 2,
    PHOrbObstacleOrbEffect = 4, PHOrbObstacleSpecialOrbs = 8,
    PHOrbObstacleSpinner = 16, PHOrbObstacleLocked = 32, PHOrbObstacleWeakened = 64,
    PHOrbObstacleJammer = 128, PHOrbObstaclePoison = 256,
    PHOrbObstacleMortalPoison = 512, PHOrbObstacleBomb = 1024,
    PHOrbObstacleCloud = 2048, PHOrbObstacleTape = 4096, PHOrbObstacleBlind = 8192,
    PHOrbObstacleSuperBlind = 16384, PHOrbObstacleNail = 32768,
    PHOrbObstacleThorn = 65536, PHOrbObstacleFixedStart = 131072,
    PHOrbObstacleCombo = 262144, PHOrbObstacleMatchRule = 524288
};

enum {
    PHOrbPlayerAwokenBind = 1, PHOrbPlayerMemberBind = 2, PHOrbPlayerSkillSeal = 4
};

typedef struct {
    uint32_t selection; // Raw native skill choice; UINT32_MAX means automatic base/assist selection.
    uint16_t number, charge, assistCatalogID, skillLevel[2], skillUses[2]; // skillUses counts type-268 limited uses only.
    // Compatibility view populated by the shared PHBattleMemberIdentity
    // decoder; source IDs are independent of the effective assistCatalogID.
    uint16_t sourceCatalogIDs[2];
    uint32_t nativeCatalogIDs[2]; // Effective body and assist, including fixed variants.
    // Current usable form is number. During a validated native temporary
    // transformation, identityNumber/identityAssist retain the underlying
    // loadout for plan continuity only; never use them to activate a skill.
    uint16_t identityNumber, identityAssist, temporaryID, temporaryTurns;
    uint8_t state, skillStage[2], cachedSkillStage[2];
    uint16_t assistState; // Native protected +472: low byte 172 retains the assist, type 250 clears it to zero.
    bool active, bound, temporaryKnown;
} PHOrbSkillMember;

typedef enum { PHOrbSkillAutomatic, PHOrbSkillBody, PHOrbSkillAssist, PHOrbSkillBodyOrAssist } PHOrbSkillSource;
// BodyOrAssist constrains the current body ID, but permits the charged assist
// when the native dialog cannot select that body. Its receipt is distinct.
typedef struct { PHOrbSkillSource source; uint32_t skill; } PHOrbSkillRequest;

enum {
    PHOrbSkillWindowScene = 1u << 0, PHOrbSkillWindowHP = 1u << 1,
    PHOrbSkillWindowMemberAnimation = 1u << 2, PHOrbSkillWindowSeal = 1u << 3,
    PHOrbSkillWindowSpecial = 1u << 4, PHOrbSkillWindowMovement = 1u << 5,
    PHOrbSkillWindowEnemyTurn = 1u << 6, PHOrbSkillWindowInput = 1u << 7,
    PHOrbSkillWindowSpecialMode = 1u << 8, PHOrbSkillWindowLimit = 1u << 9,
    PHOrbSkillWindowTimedAnimation = 1u << 10, PHOrbSkillWindowTutorial = 1u << 11,
    PHOrbSkillWindowDungeon = 1u << 12, PHOrbSkillWindowEnemyParts = 1u << 13,
    PHOrbSkillWindowEnemyAction = 1u << 14, PHOrbSkillWindowNoEnemy = 1u << 15,
    PHOrbSkillWindowResize = 1u << 16,
    PHOrbSkillWindowPersistent = PHOrbSkillWindowSeal | PHOrbSkillWindowLimit |
        PHOrbSkillWindowTutorial | PHOrbSkillWindowDungeon | PHOrbSkillWindowEnemyParts
};

// Native parts have their own signed mode and protected HP, not ordinary HP.
// Negative mode means absent; hp is UINT64_MAX in that case (native sentinel).
typedef struct {
    uint64_t hp;
    int8_t mode, owner;
    uint8_t index;
    bool known;
} PHOrbEnemyPartState;

// Populated only by the explicit automation reader. Ordinary previews do not
// call skill getters (some native getters lazily mutate cooldown caches).
typedef struct {
    PHOrbSkillMember members[6];
    PHOrbEnemyPartState parts[8];
    uint32_t hp, maximumHP;
    uint16_t skillUses;
    uint8_t enemyEffects, attributeAbsorbColors, playerBypass, activeEnemies, playerEffects, partsMask;
    bool valid, window, busy, enemiesKnown, boardKnown, hpKnown, statusKnown, awakeningRestricted;
    uint32_t windowBlocks; // Read-only reasons for the existing native window gates.
    bool windowBlocksKnown;
    // Phase 2 also runs the enemy scheduler before accepting local actions.
    uint8_t fourEnemyDueMask;
    bool fourEnemyTimingKnown, fourEnemyFinishing;
} PHOrbAutomationState;

// Fresh single-player plan evidence. Target geometry belongs to the native
// enemy hitbox; part liveness uses its signed mode and living owner.
typedef struct {
    uint64_t hp, maximumHP;
    uintptr_t parameter; // Verified ordinary-enemy catalog record; never exported.
    PHOrbEnemyPartState part;
    uint32_t catalogID;
    int32_t countdown;
    float targetX, targetY;
    int16_t targetWidth, targetHeight, targetMaximumY, targetBlockMode;
    uint16_t flags, targetBlockTurns;
    uint16_t attributeAbsorbTurns, attributeAbsorbColors;
    uint8_t effects, active;
    bool hpKnown, identityKnown, targetable, attributeAbsorbKnown;
} PHOrbFixedPlanEnemy;
typedef struct {
    PHOrbFixedPlanEnemy enemies[8];
    uint32_t targetInputMode;
    uint16_t forcedTargetTurns;
    int16_t memberSelection;
    uint8_t count, aliveMask, partsMask, targetDebounce;
    int8_t target;
    bool valid, targetKnown, targetWindowKnown, targetAllowed;
} PHOrbFixedPlanState;

// Current 8P fixed records. Their encyclopedia numbers alone never grant a
// skill intent. Unknown effect families remain readable but cannot be cast.
typedef struct {
    uintptr_t parameter;
    uint64_t skillSignature, leaderSignature;
    uint32_t catalogID, activeSkill, rootSkill, leaderSkill;
    uint16_t cooldown;
    uint8_t sourceSlot, boardColors, generate[6], convert[6];
    uint8_t attackColors, attackLength, comboColors, comboLength, addedCombos;
    uint16_t attackPercent;
    bool skillKnown, leaderKnown, noSkyfall, unlock;
} PHOrbEightMember;
typedef struct {
    PHOrbEightMember members[6];
    uintptr_t teamBank, catalog, skills;
    uint32_t catalogCount, catalogRecords, skillCount;
    bool valid;
} PHOrbEightState;

// Native effect receipt: the root skill and catalog are retained at first
// application, and the executing slot/source identify that particular use.
// Per-member +488/+504 counters only count limited-use (type 268) skills.
typedef struct {
    uint32_t skill, catalogID;
    uint16_t slot;
    uint8_t source;
    bool valid;
} PHOrbEightSkillReceipt;

// 4P conversion/HP recovery is an independent, one-board capability. The exact
// native effect sequence is retained; partial decoding cannot authorize use.
enum { PHOrbFourExtraSlot = 5, PHOrbFourSkillSlots = 6 };
typedef struct { uint16_t type; int32_t params[8]; } PHOrbFourEffect;
typedef struct {
    uintptr_t parameter;
    uint32_t catalogID, rootSkill, activeSkill;
    uint64_t signature;
    uint16_t cooldown, unsupportedEffect;
    uint8_t sourceSlot, effectCount;
    bool known;
    PHOrbFourEffect effects[16];
} PHOrbFourMember;
typedef struct {
    PHOrbFourMember members[PHOrbFourSkillSlots];
    uintptr_t catalog, skills;
    uint32_t catalogCount, catalogRecords, skillCount;
    uint64_t healRateSignature;
    uint32_t healRate; // Native dungeon regendn, in basis points.
    bool healRateKnown;
    bool valid;
} PHOrbFourSkills;

// Optional, timestamped observations for diagnostics only. Neither these
// fields nor their absence participate in skill or gesture authorization.
typedef enum {
    PHOrbObservationNotRequested, PHOrbObservationReady, PHOrbObservationUnavailable,
    PHOrbObservationTransition, PHOrbObservationMultiplayer, PHOrbObservationChanged
} PHOrbObservationStatus;
typedef enum {
    PHOrbChargeUnknown, PHOrbChargeNoSkill, PHOrbChargeBelowBody,
    PHOrbChargeBody, PHOrbChargeAssist
} PHOrbChargeWindow;
enum {
    PHOrbLInactive = 1u << 0, PHOrbLBound = 1u << 1, PHOrbLAwokenBind = 1u << 2,
    PHOrbLAwakeningsDisabled = 1u << 3, PHOrbLLatentsDisabled = 1u << 4,
    PHOrbLNoLatent = 1u << 5, PHOrbLNoAwakening = 1u << 6,
    PHOrbLUnknownLatents = 1u << 7, PHOrbLUnknownAwakenings = 1u << 8,
    PHOrbLDynamicAwakenings = 1u << 9, PHOrbLUnknownAttributes = 1u << 10,
    PHOrbLUnknownRules = 1u << 11
};
typedef struct {
    uint32_t skillIDs[2], rootSkillIDs[2], catalogIDs[2];
    uint16_t number, sourceAssist, activeAssist, charge, catalogCooldown[2];
    uint16_t bodyCooldown, totalCooldown, chargeToBody, chargeToAssist, lBlockers;
    uint8_t stage[2], cachedStage[2], lAwakenings, lColors, assistRecoveryLatents;
    PHOrbChargeWindow chargeWindow;
    bool active, bound, temporaryForm, assistRetained, assistVariantUnsupported;
    bool skillKnown[2], cooldownKnown[2], thresholdsKnown, familyKnown, sourceFamilyEqual;
    bool latentKnown, lAwakeningsKnown, lAttributesKnown, lEligibilityKnown;
} PHOrbMemberObservation;
typedef struct {
    uint64_t hp;
    PHOrbEnemyPartState part;
    uint16_t effectTurns[4], effectMasks[4];
    uint8_t effects;
    bool present, parts, hpKnown, actionBusy, effectsKnown;
} PHOrbEnemyObservation;
typedef struct {
    PHOrbMemberObservation members[6];
    PHOrbEnemyObservation enemies[8];
    PHOrbObservationStatus status;
    uint32_t hp, maximumHP;
    int32_t dungeonCooldownAdjustment;
    int16_t assistVoidTurns;
    uint8_t enemyCount, activeEnemies, dungeonFlags;
    bool hpKnown, enemiesKnown, rulesKnown, cooldownAdjustmentKnown, assistVoidKnown, assistVoidFresh;
} PHOrbBattleObservation;

// Fresh action-specific evidence, separate from the optional diagnostic cache.
// Per-color amounts count each eligible member once, regardless of duplicate
// attributes. They predict L recovery, never healing or survival.
typedef struct {
    uint16_t turns, perColor[5], blockers[6];
    uint16_t numbers[6], sourceAssists[6], activeAssists[6], assistStates[6];
    uint16_t temporaryIDs[6], temporaryTurns[6];
    uint8_t colors[6], awakenings[6], latents[6], providers[5];
    uint8_t unknownMembers, retainedAssists, dungeonFlags;
    bool valid, fresh;
    // Optional ordinary-solo recovery-turn evidence. Zero preserves the
    // original full-L policy for old/unknown captures and unmatchable recovery.
    uint64_t leaderSignature;
    uint32_t leaderSkillIDs[2];
    PHOrbGoalSet leaderGoals, leaderShieldGoals, leaderAttackGoals;
    // Conditional RCV boosts can improve a recipe without gating ATK or shields.
    PHOrbGoalSet leaderRecoveryGoals;
    uint8_t leaderRecoverySkillUses;
    uint8_t leaderAttackMinimumCombo;
    bool leaderAttackGoalsKnown;
    uint8_t leaderShieldMinimumCombo;
    bool leaderShieldKnown, leaderAttackFloorKnown, leaderAttackUnavailable, leaderShieldUnavailable;
    uint8_t heartFourProviders, leaderMinimumTotalCombo, leaderMinimumSkillUses;
    bool leaderGoalsKnown, leaderGoalsPartial, leaderGoalOverflow, heartFourKnown, turnEndTickKnown;
    PHOrbHealingState healing;
    uint32_t oneHeartHealLower;
    uint64_t heartFloorSignature;
    uint8_t attackFour[5], attackColumn[5];
    bool attackAwakeningsKnown;
    PHOrbAttackRoster attackRoster;
    PHOrbAttackScale leaderAttackScales[4];
    uint8_t leaderAttackScaleCount;
} PHOrbAssistRecoveryState;

// One ordinary enemy turn, including the outcome in which the last spawn dies.
// The digest binds both captures and every subsequent use to the same sources.
typedef struct {
    uint8_t source[32], enemies;
    uint32_t damageUpper, pendingDamage, oneHeartHealLower;
    bool known;
} PHOrbEnemyTurnBound;

// Current enemy countermeasures, captured again for this action. This is not
// an enemy AI forecast. Raw durations retain flags for exact race checks.
enum { PHOrbMaxComboEffects = 24 };
typedef enum { PHOrbComboLink, PHOrbComboColors, PHOrbComboGroups,
    PHOrbComboHeartCross, PHOrbComboL, PHOrbComboAwakenings, PHOrbComboColumns,
    PHOrbComboAwakening, PHOrbComboAllLinks } PHOrbComboEffectKind;
typedef struct {
    uint32_t condition;
    uint16_t combos;
    uint8_t kind, source, minimum, colors[5]; // source: leader/helper/badge = 0/1/2.
} PHOrbComboEffect;
typedef struct {
    PHOrbComboEffect effects[PHOrbMaxComboEffects];
    uint64_t sourceSignature;
    uint8_t count, attackColors, awakeningColors[5], columnColors;
    uint8_t pairedAwakenings; // Bits 0..2: effective providers for awakenings 133..135.
    uint8_t rainbowOwnerColors[3], colorComboColors; // 79..81 holder attributes, 73..77 effective colors.
    bool valid;
} PHOrbComboBonusState;
typedef struct {
    uint64_t hp[8];
    PHOrbEnemyPartState parts[8];
    uint16_t flags[8], turns[8], thresholds[8], upperTurns[8], bypassTurns, bypassDelay;
    uint16_t adjustmentTurns, subtractTurns, subtract;
    int8_t adjustment;
    uint8_t enemyCount, aliveMask, avoidAttributeColors;
    bool valid;
    PHOrbComboBonusState bonus;
} PHOrbEnemyComboState;

typedef enum {
    PHOrbSpinnerInactive, PHOrbSpinnerReady, PHOrbSpinnerBadCount,
    PHOrbSpinnerBadPeriod, PHOrbSpinnerBadColors, PHOrbSpinnerBadRows,
    PHOrbSpinnerCountMismatch, PHOrbSpinnerBadPhase
} PHOrbSpinnerReadStatus;

typedef enum {
    PHOrbMultiplayerNone, PHOrbMultiplayerThree, PHOrbMultiplayerFour,
    PHOrbMultiplayerEight, PHOrbMultiplayerUnsupported, PHOrbMultiplayerThreeSolo
} PHOrbMultiplayerKind;

// Read-only native operation context. Multiplayer mode values are selectors,
// not player counts. Full 8P Auto requires a separate explicit match intent.
typedef struct {
    PHOrbMultiplayerKind kind;
    uint32_t turnSerial, teamCount, localSeat, viewTeam, localStatus;
    uint32_t networkFlags, syncState, syncStep, connectionState;
    uint32_t disconnectSeat, disconnectStatus;
    uint8_t countdownReady, finished, resolvePending, clockFlags;
    bool known, clockKnown, disconnectKnown;
    uint8_t recoverySource, recoveryFlags, continuationOwnerFlags;
    bool continuationOwnerKnown, continuationDialog;
    uint64_t clockStart;
    double remainingSeconds;
} PHOrbMultiplayerState;

// Current native view, independently checked against the local team descriptor.
// Multiplayer IDs cannot be supplied by saved teams or a previous turn.
typedef struct {
    uintptr_t teamBank, parameters[2], extraRows;
    uint32_t catalogIDs[2], skillIDs[2], parameterIDs[2];
    uint32_t extraSelection, extraRecord, extraSkill;
    uint16_t sourceCatalogIDs[2], formIDs[2], temporaryIDs[2], temporaryTurns[2];
    uint16_t extraCount;
    uint8_t sourceSlots[2], activeFlags[2], extraFlags[2];
    bool known, extraHelper; // Four-player extra skill has no helper leader skill.
} PHOrbLeaderContext;

typedef enum {
    PHOrbLeaderReadNotAttempted, PHOrbLeaderReadReady, PHOrbLeaderReadInputContext,
    PHOrbLeaderReadCatalog, PHOrbLeaderReadCatalogCapacity, PHOrbLeaderReadOwner,
    PHOrbLeaderReadSkillTable, PHOrbLeaderReadKeys, PHOrbLeaderReadMember,
    PHOrbLeaderReadSource, PHOrbLeaderReadBase, PHOrbLeaderReadForm,
    PHOrbLeaderReadTemporary, PHOrbLeaderReadTemporaryTurns, PHOrbLeaderReadExtraHelper,
    PHOrbLeaderReadExtraRegistry, PHOrbLeaderReadExtraSelection, PHOrbLeaderReadExtraRow,
    PHOrbLeaderReadExtraSkill, PHOrbLeaderReadMemberState, PHOrbLeaderReadTransform,
    PHOrbLeaderReadParameter, PHOrbLeaderReadSkill, PHOrbLeaderReadDuplicateSource,
    PHOrbLeaderReadPairChanged, PHOrbLeaderReadCatalogChanged, PHOrbLeaderReadOwnerChanged,
    PHOrbLeaderReadSkillTableChanged, PHOrbLeaderReadKeysChanged
} PHOrbLeaderReadStatus;

// Observations from the last attempted check, including failed optional reads.
// Never used for planning/identity. No guest pointers, protected keys or account data.
typedef struct {
    PHOrbLeaderReadStatus status;
    uint32_t catalogCount, catalogRecords, skillCount, catalogIndex;
    uint32_t catalogID, parameterID, skillID, sourceSlot, sourceCatalogID;
    uint32_t formID, temporaryID, temporaryTurns, extraSelection, extraRecord, extraSkill;
    uint16_t extraCount;
    uint8_t pass, visibleSlot, activeFlags, extraFlags, ownerFlags, ownerBusy;
    bool ownerBankMatches, parameterMatches;
} PHOrbLeaderReadDiagnostics;

typedef struct {
    uint16_t skillTurns; // Native signed ten-bit duration, masked to ten bits.
    uint8_t stageFlag; // Native no-skyfall bit only.
    bool known; // Narrow sufficient sources; false/inactive does not prove skyfall.
} PHOrbNoSkyfallState;

typedef struct {
    PHBattleIdentity identity;
    PHOrbBoard board;
    PHInputState input;
    uintptr_t inputManager, dragged;
    uint32_t phase, wave, moves;
    uint16_t remainingFrames; // Raw native counter, before any pending first-swap debit.
    int16_t firstSwapModifierTenths;
    bool firstSwapPending; // Prospective grab or a held token before the first native swap.
    PHOrbMasterClock masterClock; // Optional read-only awakening 141 operation clock.
    uint16_t leaderNumbers[2]; // Current visible leader/helper, encyclopedia IDs.
    PHOrbLeaderContext leaderContext;
    PHOrbLeaderReadDiagnostics leaderRead;
    uint32_t obstacles;
    uint16_t spinnerTurns, spinnerPeriodFrames, unmatchableTurns, tapeRowTurns, tapeColumnTurns, cloudTurns;
    uint32_t spinnerRawCount, spinnerRawPeriod, spinnerRawColors;
    // 0x1005AB350: shared countdown (frames until the next colour step).
    // It keeps running during a drag: 0x10060D1F0 sets the impl+600477 gate
    // in phase 2, and 0x1005AFA74 clears it for a member skill tap, not a grab.
    uint16_t spinnerCountdown; bool spinnerCountdownKnown;
    uint8_t spinnerRawRows[6], spinnerStoredCells;
    PHOrbSpinnerReadStatus spinnerReadStatus;
    uint8_t fps, minErase, freeMovement;
    // Native resize interpolation is independent of battle phase. Identity
    // remains readable while the orb geometry is unavailable for planning.
    float resizeProgress, resizeTarget;
    bool boardTransition;
    // Raw scene/input blockers are clear. This permits only passive 4P
    // waiting; ordinary preview and native input still require phase 2.
    bool fourWaitReady;
    bool fourRevivalKnown;
    uint32_t fourRevivalSerial;
    bool present, valid, settled, ordinary, multiplayerDisabled, leadersValid, unmatchableKnown;
    PHOrbAutomationState automation;
    PHOrbThornState thorns;
    PHOrbMultiplayerState multiplayer;
    PHOrbBattleObservation observation;
    PHOrbAssistRecoveryState assistRecovery;
    PHOrbEnemyTurnBound enemyTurn;
    // Same provider layout; awakenings are effective TPA (27/96), latents 41.
    // Used by fresh single-player common/fixed-board recovery proofs.
    PHOrbAssistRecoveryState unmatchableRecovery;
    PHOrbEnemyComboState enemyCombo;
    PHOrbFixedPlanState fixedPlan;
    PHOrbEightState eight;
    PHOrbEightSkillReceipt eightReceipt;
    PHOrbFourSkills fourSkills;
    PHOrbEightSkillReceipt fourReceipt; // Same native receipt layout, separate authority.
    // Captured from the existing token-pool read. Motion is observation only;
    // it is not swapped board metadata or a replacement for token identity.
    uint8_t orbMotion[PHOrbMaxCells];
    bool orbMotionKnown;
    bool verifyFixedRelease;
    bool verifyTeamRelease; // Completed team-aware route; cleanup must clear this gate.
    PHOrbNoSkyfallState noSkyfall;
    bool verifyCascadeShapes; // Bound input policy; cleanup must clear this gate.
} PHOrbSnapshot;

enum { PHOrbRouteMaxFishingExchanges = 6, PHOrbRouteMaxHazardReturns = 2 };
typedef struct { uint8_t entry, exit, take, leave; } PHOrbFishingExchange;

// Bounded diagnostics for generic beam pruning, not a solvability proof.
// Includes generic one-entry fishing; specialised guides/multi-fishing are separate.
enum { PHOrbBeamSampleLimit = 16 };
typedef struct {
    uint16_t candidates, kept, elite, repairRank;
    uint8_t pass, depth, repairs, repairGoals;
} PHOrbBeamSample;
typedef struct {
    uint32_t rounds, candidates, kept, nodeCopies, repairKept;
    uint64_t selectionMicros;
    PHOrbBeamSample samples[PHOrbBeamSampleLimit];
} PHOrbBeamDiagnostics;

// Per solve. Worker counts include the caller. Extra work is performed by
// workers but not charged to the retained candidate counters on PHOrbRoute.
typedef struct {
    uint8_t workerLimit, peakWorkers;
    bool poolBusy;
    uint32_t parallelLayers, resumedLayers, duplicateCandidates;
    uint32_t extraEvaluationCalls, extraCacheHits;
    uint64_t parallelMicros; // Wall time in parallel expansion, excluding merge/selection.
} PHOrbExpansionDiagnostics;

typedef struct {
    uint8_t targetCombos, passes;
    bool improved;
    uint32_t candidates; // Template comparisons, separate from full route evaluations.
} PHOrbFiveGroupDiagnostics;

// Existing ordinary recovery pass only. solved requires a safe candidate
// meeting the original goals before any discarded frontier is revisited.
typedef struct {
    bool lineRepair, thornStarts, solved;
    uint8_t dropColorMask;
    uint32_t candidates;
} PHOrbSpinnerGuideDiagnostics;

enum { PHOrbAttackDirectionLimit = 4 };
typedef struct {
    uint64_t elapsedMicros; // Post-solution search only. Link rescue is outside this timer.
    PHOrbGoal goal;
    uint32_t candidates, skippedRescores;
    bool improved, linkRescue, pastOneStallStop;
} PHOrbAttackDirection;

typedef struct {
    uint8_t count, cells[PHOrbMaxSteps + 1]; // Includes the starting cell.
    uint8_t combos, erased;
    uint8_t goalHits[PHOrbMaxGoals], goalCount, matchedGoals;
    uint8_t poisonErased, unmatchedBombs;
    uint8_t thornContacts, heartFours, heartMatches;
    uint32_t thornDamage;
    uint32_t evaluated, elapsedMS;
    uint8_t searchPasses, backtracks, exploredDepth;
    bool deadlineReached, goalsMet, hazardsSafe;
    uint8_t mortalPoisonErased;
    bool diagonal; // Captured gesture policy; match connectivity remains four-way.
    uint32_t evaluationCalls, evaluationCacheHits;
    // Fishing: the held orb enters this one spinner cell once, while it shows
    // fishColor. The displaced orb leaves with that colour (0x100608738 swaps
    // blocks; 0x1005AB350 recolours only state-0 orbs in the cell, and a held
    // orb is state 4). The session waits for the colour before this step.
    bool fishing;
    uint8_t fishCell, fishColor;
    // Explicit repeated exchanges use the same selected cell. Zero keeps the
    // legacy single-entry contract above; nonzero requires every entry/exit
    // in the complete list, even when only a prefix is replayed.
    uint8_t fishingExchangeCount;
    bool allowThornFishing;
    PHOrbFishingExchange fishingExchanges[PHOrbRouteMaxFishingExchanges];
    uint8_t squareRecoveryPasses; // Subset of searchPasses, at most two; same deadline.
    uint8_t cascadeRecoveryPasses; // Subset of searchPasses; actual gravity-board hints.
    uint8_t heartThreeGuidePasses; // 4P low HP, retained drag and optional fresh starts on the same deadline.
    uint8_t heartFourGuidePasses; // Passes seeking a first-wave four with effective recovery awakenings.
    uint8_t heartRecoveryGuidePasses; // Ordinary heart recovery when a separate effective four is unavailable.
    uint8_t attackAlternativePasses, attackAlternativeImprovements; // At most four optional directions, same deadline.
    uint32_t attackAlternativeCandidates; // Includes guided nodes that cannot beat the retained route.
    uint8_t sixFourRepairPasses; // Subset of searchPasses; full-gesture segment repair, at most two.
    uint32_t sixFourRepairCandidates; // Entire resulting layouts evaluated under the original contract.
    uint8_t sixFourGuidePasses; // Subset of searchPasses; cached per-colour template beams, at most 48.
    uint32_t sixFourGuideCandidates; // Search hints only; winners require full original phase evaluation.
    PHOrbBeamDiagnostics beamSelection;
    uint8_t firstWaveCombos;
    uint8_t comboDiversityPasses;
    // A nonzero first mask marks a solo hazard-return route. Each exchange
    // takes a color in its mask. These bytes occupy the old alignment gap.
    uint8_t hazardTakeColors[PHOrbRouteMaxHazardReturns];
    uint32_t comboDiversityCandidates, comboDiversityRounds;
    PHOrbExpansionDiagnostics beamExpansion;
    PHOrbFiveGroupDiagnostics fiveGroupGuide;
    PHOrbSpinnerGuideDiagnostics spinnerGuide;
    // Solver wall time from attempt start. A solved route may take less than one microsecond.
    uint64_t firstSolutionMicros, lastImprovementMicros;
    uint64_t attackAlternativeMicros; // Optional directions after a legal solution, excluding link rescue.
    bool attackAlternativesStoppedEarly;
    PHOrbAttackDirection attackDirections[PHOrbAttackDirectionLimit]; // One per attempted direction, in search order.
} PHOrbRoute;

bool PHOrbDimensionsSupported(unsigned width, unsigned height);
bool PHOrbBoardValid(const PHOrbBoard *board);
bool PHOrbStageAttributeAvoidanceAllowed(const PHOrbSnapshot *state, uint8_t colors);
bool PHOrbSpinnerSupported(const PHOrbBoard *board);
unsigned PHOrbSpinnerVariants(const PHOrbBoard *board);
uint8_t PHOrbSpinnerType(const PHOrbBoard *board, unsigned cell, unsigned phase);
// Check a donor outside the spinner before an explicit exit. Projection is
// for the selected cell after that exit and preserves the donor's identity.
bool PHOrbCanReturnHazard(const PHOrbBoard *board, unsigned cell);
bool PHOrbProjectHazardReturn(const PHOrbBoard *board, unsigned cell, PHOrbBoard *result);
uint64_t PHOrbBlockedCells(const PHOrbBoard *board);
bool PHOrbCanStartAt(const PHOrbBoard *board, unsigned cell);
uint32_t PHOrbThornDamage(unsigned percent, uint32_t maximumHP);
bool PHOrbCanEnterThorn(const PHOrbSnapshot *state, unsigned cell);
// Current board is the confirmed prefix. Counts only subsequent target-token
// contacts; holding/waiting and already pending damage are not counted twice.
bool PHOrbRemainingThornBudget(const PHOrbBoard *board, const PHOrbRoute *route, unsigned confirmed,
    const PHOrbThornState *thorns, uint32_t *damage, uint8_t *contacts);
void PHOrbColorCountRange(const PHOrbBoard *board, unsigned color, unsigned *minimum, unsigned *maximum);
void PHOrbColorCountRangeExcludingColumns(const PHOrbBoard *board, unsigned color, unsigned excludedColumns,
    unsigned *minimum, unsigned *maximum);
bool PHOrbSameBoard(const PHOrbBoard *a, const PHOrbBoard *b);
// Spinner colors may advance only by a shared phase. Tokens, gameplay flags,
// enhancement, geometry and all restrictions must still agree. Fixed-start
// dimming is visual and is cleared by native start acceptance.
bool PHOrbSamePlanBoard(const PHOrbBoard *a, const PHOrbBoard *b);
// Multi-take input only: the selected spinner can have a new relative phase
// after an exchange. Untouched spinners still share one phase, all tokens and
// metadata remain exact except the existing ordinary-darkness/fixed-start
// visual flag tolerance, and the selected cell cannot recolor while held.
bool PHOrbSameFishingPlanBoard(const PHOrbBoard *a, const PHOrbBoard *b, unsigned fishCell, uintptr_t heldToken);
bool PHOrbSameTurn(const PHOrbSnapshot *a, const PHOrbSnapshot *b);
bool PHOrbNoSkyfallConfirmed(const PHOrbSnapshot *state);
bool PHOrbSameNoSkyfall(const PHOrbSnapshot *a, const PHOrbSnapshot *b);
PHOrbMultiplayerKind PHOrbMultiplayerMode(int16_t mode, uint32_t multiplayer);
bool PHOrbMultiplayerTransitionAllowed(PHOrbMultiplayerKind from, PHOrbMultiplayerKind to);
bool PHOrbMultiplayerWindow(const PHOrbSnapshot *state);
bool PHOrbMultiplayerNetworkReady(const PHOrbMultiplayerState *state);
bool PHOrbMultiplayerLocalReady(const PHOrbMultiplayerState *state);
bool PHOrbSameMultiplayerTurn(const PHOrbMultiplayerState *a, const PHOrbMultiplayerState *b);
// Reviewed native clear/result phases only; ordinary floor/skill transitions
// (including 8P phase 69) are not terminal. Requires a valid metadata read.
bool PHOrbBattleEnded(const PHOrbSnapshot *state);
bool PHOrbEightMatchReady(const PHOrbSnapshot *state);
bool PHOrbSameEightMatch(const PHOrbSnapshot *a, const PHOrbSnapshot *b);
bool PHOrbSameEightTeam(const PHOrbEightState *a, const PHOrbEightState *b);
bool PHOrbEightSkillAcknowledged(const PHOrbSnapshot *before, const PHOrbSnapshot *after, unsigned slot);
bool PHOrbInputContextReady(const PHOrbSnapshot *state);
// Read-only planning scope. Input still needs a fresh explicit one-shot lease.
bool PHOrbSmartPlanningMode(const PHOrbSnapshot *state);
const char *PHOrbLeaderReadStatusName(PHOrbLeaderReadStatus status);
bool PHOrbLeaderContextReady(const PHOrbSnapshot *state);
bool PHOrbSameLeaders(const PHOrbSnapshot *a, const PHOrbSnapshot *b);
bool PHOrbGoalsValid(const PHOrbGoalSet *goals);
// Returns a column's index when the full lines cannot share one group.
// PHOrbMaxGoals means the two requirements do not conflict.
unsigned PHOrbRowColumnConflict(const PHOrbGoalSet *goals);
// Fixed-color lower bounds. An ordinary column can share a larger group.
// shapeOrbs excludes length clauses so a new assist L can still satisfy them.
typedef struct { unsigned shapeOrbs, orbs, groups; } PHOrbGroupDemand;
PHOrbGroupDemand PHOrbFixedGroupDemand(const PHOrbGoalSet *goals, unsigned color, unsigned height, unsigned minimum);
// The board-independent form omits full rows and columns.
unsigned PHOrbRequiredShapeOrbs(const PHOrbGoalSet *goals, unsigned color);
unsigned PHOrbRequiredShapeOrbsForHeight(const PHOrbGoalSet *goals, unsigned color, unsigned height);
// Minimum safe L credit. Search prefers the whole duration before using this floor.
unsigned PHOrbAssistRecoveryTargetTurns(const PHOrbAssistRecoveryState *recovery);
// One alternative-color L clause can vary by phase. Price each group count
// against the other mandatory shapes. Extra clauses use disjoint color masks.
typedef struct {
    unsigned colors, index, mandatory, maxExtra;
    uint8_t namedColors[5]; // Equal-rate alternatives use the first color's slot.
    unsigned required[5][PHOrbMaxCells / 5];
} PHOrbSharedL;
typedef struct {
    PHOrbGoalSet goals;
    unsigned predictedTurns, groups, addedGroups, providers, sharedGroups;
    bool goalLimit;
} PHOrbAssistLAllocation;
PHOrbSharedL PHOrbSharedRecoveryL(const PHOrbBoard *board, const PHOrbGoalSet *goals, const PHOrbAssistRecoveryState *recovery);
unsigned PHOrbNamedLCapacity(const PHOrbSharedL *shared, unsigned color, unsigned capacity);
bool PHOrbSharedLSupplied(const PHOrbSharedL *shared, const unsigned inventory[PHOrbTypes], const PHOrbGoalSet *goals);
bool PHOrbCanShareSingleL(const PHOrbGoalSet *goals);
bool PHOrbSetAssistL(PHOrbGoalSet *goals, unsigned colors, unsigned count);
bool PHOrbAllocateAssistL(const PHOrbBoard *board, const PHOrbGoalSet *base, const PHOrbAssistRecoveryState *recovery,
    const PHOrbSharedL *shared, const unsigned existing[5], const uint8_t counts[5], unsigned extra, unsigned target,
    bool minimal, PHOrbAssistLAllocation *allocation);
bool PHOrbShapeInventoryAvailable(const PHOrbBoard *board, const PHOrbGoalSet *goals);
bool PHOrbSameAssistRecovery(const PHOrbAssistRecoveryState *a, const PHOrbAssistRecoveryState *b);
bool PHOrbSameEnemyTurnBound(const PHOrbEnemyTurnBound *a, const PHOrbEnemyTurnBound *b);
bool PHOrbCanTakeEnemyTurn(const PHOrbSnapshot *state, bool firstWaveHearts);
bool PHOrbSameEnemyCombo(const PHOrbEnemyComboState *a, const PHOrbEnemyComboState *b);
bool PHOrbSameFixedPlan(const PHOrbFixedPlanState *a, const PHOrbFixedPlanState *b);
// Zero means no additional Combo goal. False means evidence is unavailable.
bool PHOrbEnemyComboRequirement(const PHOrbEnemyComboState *state, unsigned *minimum);
// Guaranteed by existing goals only; never discounts the user's own Combo goal.
unsigned PHOrbGuaranteedComboBonuses(const PHOrbComboBonusState *state, const PHOrbGoalSet *goals,
                                     unsigned width, unsigned height, unsigned perSource[3]);
// Same calculation with per-effect credits. All outputs stay zero if the
// evidence is invalid or the aggregate exceeds the supported bound.
unsigned PHOrbGuaranteedComboBonusProof(const PHOrbComboBonusState *state, const PHOrbGoalSet *goals,
    unsigned width, unsigned height, unsigned perSource[3], unsigned perEffect[PHOrbMaxComboEffects]);
bool PHOrbAdjacent(unsigned a, unsigned b, unsigned width, unsigned height);
bool PHOrbMoveAdjacent(unsigned a, unsigned b, unsigned width, unsigned height, bool diagonal);
bool PHOrbReplay(const PHOrbBoard *board, const PHOrbRoute *route, unsigned through, PHOrbBoard *result);
// One acknowledged-step prediction from the actual pre-step board, not the
// original route board. The caller must already have accepted a full replay.
// step is the one-based target path index. Entry requires the observed take
// color. An exit keeps the declared donor's raw color until native readback,
// while PHOrbReplay projects its first enabled tick. Failure leaves result unchanged.
bool PHOrbReplayFishingStep(const PHOrbBoard *board, const PHOrbRoute *route, unsigned step, PHOrbBoard *result);
unsigned PHOrbAvailableMoveFrames(const PHOrbSnapshot *state);
bool PHOrbCanPreview(const PHOrbSnapshot *state);
bool PHOrbSameSkillState(const PHOrbAutomationState *before, const PHOrbAutomationState *after);
bool PHOrbSameAutomation(const PHOrbSnapshot *a, const PHOrbSnapshot *b);
bool PHOrbSameAutomationExceptWindow(const PHOrbSnapshot *a, const PHOrbSnapshot *b);
bool PHOrbSamePlayerState(const PHOrbSnapshot *a, const PHOrbSnapshot *b);
uint32_t PHOrbBoardObstacles(const PHOrbSnapshot *state);

#ifdef __cplusplus
}
#endif
