#include <cstdlib>
#include <cstring>

#include "core/memory.h"
#include "game/actor.h"
#include "game/actor_body.h"
#include "game/actor_body_banjo.h"
#include "game/actor_body_human.h"
#include "game/actor_mind.h"
#include "game/actor_parts.h"
#include "game/actor_strategy.h"
#include "game/avatar.h"
#include "game/avatar_achievement_unlocker.h"
#include "game/avatar_actor_generator.h"
#include "game/avatar_blimp.h"
#include "game/avatar_blocker.h"
#include "game/avatar_bolt_head.h"
#include "game/avatar_breakable_monitor.h"
#include "game/avatar_buggy.h"
#include "game/avatar_component_crate.h"
#include "game/avatar_contact_detector.h"
#include "game/avatar_jiggy_frame.h"
#include "game/avatar_pit_stop.h"
#include "game/avatar_portal.h"
#include "game/avatar_projectile.h"
#include "game/avatar_projectiles.h"
#include "game/avatar_specospy.h"
#include "game/avatar_sphere_dock.h"
#include "game/avatar_spinbad.h"
#include "game/avatar_vehicle_generator.h"
#include "game/avatar_water_detector.h"
#include "game/avatar_weight_switch.h"
#include "game/avatars_banjoland.h"
#include "game/avatars_cpu.h"
#include "game/avatars_cpu_creator_locator.h"
#include "game/avatars_cpu_flubber.h"
#include "game/avatars_fx.h"
#include "game/avatars_gates.h"
#include "game/avatars_incidental.h"
#include "game/avatars_nutty_acres.h"
#include "game/avatars_nutty_acres_mr_patch.h"
#include "game/avatars_showdown_town.h"
#include "game/avatars_spiral_mountain.h"
#include "game/avatars_terrorium.h"
#include "game/avatars_world_of_sport.h"
#include "game/background.h"
#include "game/banjoactor.h"
#include "game/camera_modes.h"
#include "game/collectable.h"
#include "game/entity_mind_human.h"
#include "game/entity_mind_player.h"
#include "game/entity_strategy.h"
#include "game/entity_strategy_gruntbot.h"
#include "game/entity_strategy_townsfolk.h"
#include "game/entity_strategy_vehicle.h"
#include "game/objects.h"
#include "game/props.h"
#include "game/props_cpu.h"
#include "game/props_misc.h"
#include "game/rope.h"
#include "game/scene_control.h"
#include "game/scene_control_challenge.h"
#include "game/scene_control_common.h"
#include "game/scene_control_credits.h"
#include "game/scene_control_frontend.h"
#include "game/scene_control_klungo.h"
#include "game/scene_control_showdown.h"
#include "game/state_air.h"
#include "game/state_anim2.h"
#include "game/state_attack.h"
#include "game/state_drive.h"
#include "game/state_ground.h"
#include "game/state_hang.h"
#include "game/state_hurt.h"
#include "game/state_misc.h"
#include "game/state_push.h"
#include "game/state_shoot.h"
#include "game/state_summon.h"
#include "game/state_walk.h"
#include "game/state_water.h"
#include "game/state_wrench.h"
#include "game/vehicle_block_accessory.h"
#include "game/vehicle_block_blower.h"
#include "game/vehicle_block_boot.h"
#include "game/vehicle_block_class.h"
#include "game/vehicle_block_container.h"
#include "game/vehicle_block_engines.h"
#include "game/vehicle_block_extras.h"
#include "game/vehicle_block_gadgets.h"
#include "game/vehicle_block_jet.h"
#include "game/vehicle_block_lift.h"
#include "game/vehicle_block_parts.h"
#include "game/vehicle_block_ram.h"
#include "game/vehicle_block_sail.h"
#include "game/vehicle_block_seats.h"
#include "game/vehicle_block_shield.h"
#include "game/vehicle_block_specospy.h"
#include "game/vehicle_block_springs.h"
#include "game/vehicle_block_stickyball.h"
#include "game/vehicle_block_tools.h"
#include "game/vehicle_block_towbar.h"
#include "game/vehicle_block_vacomatic.h"
#include "game/vehicle_block_weapons.h"
#include "game/vehicle_block_wheel.h"
#include "game/vehicle_block_wing.h"
#include "game/vehicle_core.h"

namespace
{
// A getter that returns a class derived from ObjectClass, as the tables' type; the game's tables hold it directly.
template <auto Getter>
const ObjectClass* As()
{
    return Getter();
}

// 0x82105C98: types 0 to 35.
const ObjectTypeRecord kBaseObjectTypes[36] = {
    {"null", 0, nullptr}, // 0
    {"obj", 0, Obj_GetClass}, // 1
    {"avatar", 1, As<Avatar_GetClass>}, // 2
    {"sceneControlObj", 1, SceneControlObj_GetClass}, // 3
    {"background", 2, As<Background_GetClass>}, // 4
    {"actor", 2, As<Actor_GetClass>}, // 5
    {"actorBody", 1, ActorBody_GetClass}, // 6
    {"actorMind", 1, ActorMind_GetClass}, // 7
    {"actorStrategy", 1, ActorStrategy_GetClass}, // 8
    {"actorState", 1, ActorState_GetClass}, // 9
    {"actorMove", 1, ActorMove_GetClass}, // 10
    {"cameraObj", 1, CameraObj_GetClass}, // 11
    {"uiObj", 1, UiObj_GetClass}, // 12
    {"props", 2, Props_GetClass}, // 13
    {"entityAvatarActorGenerator", 2, EntityAvatarActorGenerator_GetClass}, // 14
    {"entityAvatarSimpleHits", 2, EntityAvatarSimpleHits_GetClass}, // 15
    {"entityAvatarFxAnimEmitter", 2, EntityAvatarFxAnimEmitter_GetClass}, // 16
    {"entityAvatarFxMotionBlur", 2, EntityAvatarFxMotionBlur_GetClass}, // 17
    {"entityAvatarFxExplodeParts", 2, EntityAvatarFxExplodeParts_GetClass}, // 18
    {"entityAvatarMiscAnimDelete", 2, EntityAvatarMiscAnimDelete_GetClass}, // 19
    {"cameraModeEditor", 11, CameraModeEditor_GetClass}, // 20
    {"cameraModeString", 11, CameraModeString_GetClass}, // 21
    {"cameraModeVehicle", 11, CameraModeVehicle_GetClass}, // 22
    {"cameraModeGame", 11, CameraModeGame_GetClass}, // 23
    {"cameraModeSpecialised", 11, CameraModeSpecialised_GetClass}, // 24
    {"entityMoveActuatorXYZnoG", 10, EntityMoveActuatorXYZnoG_GetClass}, // 25
    {"entityMoveSpecOSpy", 10, EntityMoveSpecOSpy_GetClass}, // 26
    {"entityMoveXZGravity", 10, EntityMoveXZGravity_GetClass}, // 27
    {"entityMoveXYZnoG", 10, EntityMoveXYZnoG_GetClass}, // 28
    {"entitySceneControlBaddieAttack", 3, EntitySceneControlBaddieAttack_GetClass}, // 29
    {"entitySceneControlPropGenerator", 3, EntitySceneControlPropGenerator_GetClass}, // 30
    {"entitySceneControlPropRespawner", 3, EntitySceneControlPropRespawner_GetClass}, // 31
    {"entitySceneControlRegionalLightsAnims", 3, EntitySceneControlRegionalLightsAnims_GetClass}, // 32
    {"entitySceneControlE3Demo", 3, EntitySceneControlE3Demo_GetClass}, // 33
    {"entitySceneControlFx", 3, EntitySceneControlFx_GetClass}, // 34
    {"entitySceneControlUI", 3, EntitySceneControlUI_GetClass}, // 35
};

// 0x82100B30: types 36 to 311.
const ObjectTypeRecord kGameObjectTypes[276] = {
    {"banjoactor", 5, As<Banjoactor_GetClass>}, // 36
    {"banjobg", 4, As<Banjobg_GetClass>}, // 37
    {"banjoactorBody", 6, BanjoactorBody_GetClass}, // 38
    {"banjoactorStrategy", 8, BanjoactorStrategy_GetClass}, // 39
    {"collectable", 2, Collectable_GetClass}, // 40
    {"entityAvatarAchievementUnlocker", 2, EntityAvatarAchievementUnlocker_GetClass}, // 41
    {"entityAvatarAirGate", 2, EntityAvatarAirGate_GetClass}, // 42
    {"entityAvatarBall", 2, EntityAvatarBall_GetClass}, // 43
    {"entityAvatarBanjolandCactus", 2, EntityAvatarBanjolandCactus_GetClass}, // 44
    {"entityAvatarBanjolandCactusPlatform", 2, EntityAvatarBanjolandCactusPlatform_GetClass}, // 45
    {"entityAvatarBanjolandInfoPoint", 2, EntityAvatarBanjolandInfoPoint_GetClass}, // 46
    {"entityAvatarBanjolandLoggo", 2, EntityAvatarBanjolandLoggo_GetClass}, // 47
    {"entityAvatarBanjolandMansionPiece", 2, EntityAvatarBanjolandMansionPiece_GetClass}, // 48
    {"entityAvatarBanjolandTargetzan", 2, EntityAvatarBanjolandTargetzan_GetClass}, // 49
    {"entityAvatarBlimp", 2, EntityAvatarBlimp_GetClass}, // 50
    {"entityAvatarBlocker", 2, EntityAvatarBlocker_GetClass}, // 51
    {"entityAvatarBoltHead", 2, EntityAvatarBoltHead_GetClass}, // 52
    {"entityAvatarBreakableMonitor", 2, EntityAvatarBreakableMonitor_GetClass}, // 53
    {"entityAvatarBuggy", 13, As<EntityAvatarBuggy_GetClass>}, // 54
    {"entityAvatarBuggyBoat", 54, EntityAvatarBuggyBoat_GetClass}, // 55
    {"entityAvatarBuggyCar", 54, EntityAvatarBuggyCar_GetClass}, // 56
    {"entityAvatarBuggyPlane", 54, EntityAvatarBuggyPlane_GetClass}, // 57
    {"entityAvatarBuggyPolice", 54, EntityAvatarBuggyPolice_GetClass}, // 58
    {"entityAvatarBuggyTrain", 54, EntityAvatarBuggyTrain_GetClass}, // 59
    {"entityAvatarContactDetector", 2, EntityAvatarContactDetector_GetClass}, // 60
    {"entityAvatarCPUBugZapper", 2, EntityAvatarCPUBugZapper_GetClass}, // 61
    {"entityAvatarCPUBrightnessControlUnit", 2, EntityAvatarCPUBrightnessControlUnit_GetClass}, // 62
    {"entityAvatarCPUConsoleAccessHatch", 2, EntityAvatarCPUConsoleAccessHatch_GetClass}, // 63
    {"entityAvatarCPUFlubberSponge", 2, EntityAvatarCPUFlubberSponge_GetClass}, // 64
    {"entityAvatarCPUFlubberSpongeSponge", 2, EntityAvatarCPUFlubberSpongeSponge_GetClass}, // 65
    {"entityAvatarCPUFlubberUnit", 2, EntityAvatarCPUFlubberUnit_GetClass}, // 66
    {"entityAvatarCPUFlubberFall", 2, EntityAvatarCPUFlubberFall_GetClass}, // 67
    {"entityAvatarCPUGamePlayCreatorLocator", 2, EntityAvatarCPUGamePlayCreatorLocator_GetClass}, // 68
    {"entityAvatarCPULift", 2, EntityAvatarCPULift_GetClass}, // 69
    {"entityAvatarCPUSpinningDisk", 2, EntityAvatarCPUSpinningDisk_GetClass}, // 70
    {"entityAvatarIncidentalSwarm", 2, EntityAvatarIncidentalSwarm_GetClass}, // 71
    {"entityAvatarIncidentalButterfly", 2, EntityAvatarIncidentalButterfly_GetClass}, // 72
    {"entityAvatarJiggyFrame", 2, EntityAvatarJiggyFrame_GetClass}, // 73
    {"entityAvatarNuttyAcresBomb", 2, EntityAvatarNuttyAcresBomb_GetClass}, // 74
    {"entityAvatarNuttyAcresCoconutCocoon", 2, EntityAvatarNuttyAcresCoconutCocoon_GetClass}, // 75
    {"entityAvatarNuttyAcresFireball", 2, EntityAvatarNuttyAcresFireball_GetClass}, // 76
    {"entityAvatarNuttyAcresMrPatch", 2, EntityAvatarNuttyAcresMrPatch_GetClass}, // 77
    {"entityAvatarPitStop", 2, EntityAvatarPitStop_GetClass}, // 78
    {"entityAvatarPortal", 2, EntityAvatarPortal_GetClass}, // 79
    {"entityAvatarProjectile", 2, As<EntityAvatarProjectile_GetClass>}, // 80
    {"entityAvatarProjectileEgg", 80, As<EntityAvatarProjectileEgg_GetClass>}, // 81
    {"entityAvatarProjectileEmp", 80, As<EntityAvatarProjectileEmp_GetClass>}, // 82
    {"entityAvatarProjectileCitrusSlick", 80, As<EntityAvatarProjectileCitrusSlick_GetClass>}, // 83
    {"entityAvatarProjectileClockworkKazooie", 80, As<EntityAvatarProjectileClockworkKazooie_GetClass>}, // 84
    {"entityAvatarProjectileFreezeezy", 80, As<EntityAvatarProjectileFreezeezy_GetClass>}, // 85
    {"entityAvatarProjectileGrenade", 80, As<EntityAvatarProjectileGrenade_GetClass>}, // 86
    {"entityAvatarProjectileGruntbotSpawner", 80, As<EntityAvatarProjectileGruntbotSpawner_GetClass>}, // 87
    {"entityAvatarProjectileLaser", 80, As<EntityAvatarProjectileLaser_GetClass>}, // 88
    {"entityAvatarProjectileLiquidSquirter", 80, As<EntityAvatarProjectileLiquidSquirter_GetClass>}, // 89
    {"entityAvatarProjectileMumboBombo", 80, As<EntityAvatarProjectileMumboBombo_GetClass>}, // 90
    {"entityAvatarProjectileRustbin", 80, As<EntityAvatarProjectileRustbin_GetClass>}, // 91
    {"entityAvatarProjectileTorpedile", 80, As<EntityAvatarProjectileTorpedile_GetClass>}, // 92
    {"entityAvatarProjectileWeldarsBreath", 80, As<EntityAvatarProjectileWeldarsBreath_GetClass>}, // 93
    {"entityAvatarShowDownTownCrane", 2, EntityAvatarShowDownTownCrane_GetClass}, // 94
    {"entityAvatarShowDownTownCraneSmall", 2, EntityAvatarShowDownTownCraneSmall_GetClass}, // 95
    {"entityAvatarShowDownTownGhostCharacter", 2, EntityAvatarShowDownTownGhostCharacter_GetClass}, // 96
    {"entityAvatarShowDownTownJiggyBank", 2, EntityAvatarShowDownTownJiggyBank_GetClass}, // 97
    {"entityAvatarShowDownTownJiggyTamperer", 2, EntityAvatarShowDownTownJiggyTamperer_GetClass}, // 98
    {"entityAvatarShowDownTownJigOVend", 2, EntityAvatarShowDownTownJigOVend_GetClass}, // 99
    {"entityAvatarShowDownTownLaserGate", 2, EntityAvatarShowDownTownLaserGate_GetClass}, // 100
    {"entityAvatarShowDownTownLockup", 2, EntityAvatarShowDownTownLockup_GetClass}, // 101
    {"entityAvatarShowDownTownLOGsPalace", 2, EntityAvatarShowDownTownLOGsPalace_GetClass}, // 102
    {"entityAvatarShowDownTownPoliceSpawner", 14, EntityAvatarShowDownTownPoliceSpawner_GetClass}, // 103
    {"entityAvatarShowDownTownSafeHouse", 2, EntityAvatarShowDownTownSafeHouse_GetClass}, // 104
    {"entityAvatarShowDownTownWarpPad", 2, EntityAvatarShowDownTownWarpPad_GetClass}, // 105
    {"entityAvatarSpinbad", 2, EntityAvatarSpinbad_GetClass}, // 106
    {"entityAvatarSpecospy", 2, EntityAvatarSpecospy_GetClass}, // 107
    {"entityAvatarSphereDock", 2, EntityAvatarSphereDock_GetClass}, // 108
    {"entityAvatarSpiralMountainDumpster", 2, EntityAvatarSpiralMountainDumpster_GetClass}, // 109
    {"entityAvatarSpiralMountainHoneyComb", 13, EntityAvatarSpiralMountainHoneyComb_GetClass}, // 110
    {"entityAvatarTerroriumFloatberrySeed", 2, EntityAvatarTerroriumFloatberrySeed_GetClass}, // 111
    {"entityAvatarTerroriumFlowerHead", 2, EntityAvatarTerroriumFlowerHead_GetClass}, // 112
    {"entityAvatarTerroriumFungusBall", 2, EntityAvatarTerroriumFungusBall_GetClass}, // 113
    {"entityAvatarTerroriumLiquidSquirter", 2, EntityAvatarTerroriumLiquidSquirter_GetClass}, // 114
    {"entityAvatarTerroriumButton", 2, EntityAvatarTerroriumButton_GetClass}, // 115
    {"entityAvatarTerroriumRotator", 2, EntityAvatarTerroriumRotator_GetClass}, // 116
    {"entityAvatarTerroriumMudMonster", 43, EntityAvatarTerroriumMudMonster_GetClass}, // 117
    {"entityAvatarTimedGate", 2, EntityAvatarTimedGate_GetClass}, // 118
    {"entityAvatarVehicleGenerator", 2, EntityAvatarVehicleGenerator_GetClass}, // 119
    {"entityAvatarWaterDetector", 2, EntityAvatarWaterDetector_GetClass}, // 120
    {"entityAvatarWeightSwitch", 2, EntityAvatarWeightSwitch_GetClass}, // 121
    {"entityAvatarWorldOfSportDartboardPlatform", 2, EntityAvatarWorldOfSportDartboardPlatform_GetClass}, // 122
    {"entityAvatarWorldOfSportDomino", 2, EntityAvatarWorldOfSportDomino_GetClass}, // 123
    {"entityAvatarWorldOfSportHoop", 2, EntityAvatarWorldOfSportHoop_GetClass}, // 124
    {"entityAvatarWorldOfSportHurdle", 2, EntityAvatarWorldOfSportHurdle_GetClass}, // 125
    {"entityAvatarWorldOfSportBallCover", 2, EntityAvatarWorldOfSportBallCover_GetClass}, // 126
    {"entityAvatarWorldOfSportPizzaStall", 2, EntityAvatarWorldOfSportPizzaStall_GetClass}, // 127
    {"entityAvatarWorldOfSportRostrum", 2, EntityAvatarWorldOfSportRostrum_GetClass}, // 128
    {"entityAvatarWorldOfSportScoreboard", 2, EntityAvatarWorldOfSportScoreboard_GetClass}, // 129
    {"entityAvatarWorldOfSportSumoBlock", 2, EntityAvatarWorldOfSportSumoBlock_GetClass}, // 130
    {"entityAvatarComponentCrate", 2, EntityAvatarComponentCrate_GetClass}, // 131
    {"entityBodyCamera", 38, EntityBodyCamera_GetClass}, // 132
    {"entityBodyHuman", 38, EntityBodyHuman_GetClass}, // 133
    {"entityMindHuman", 7, EntityMindHuman_GetClass}, // 134
    {"entityMindPlayer", 7, EntityMindPlayer_GetClass}, // 135
    {"entityMoveKnockDown", 10, EntityMoveKnockDown_GetClass}, // 136
    {"entityMoveXZGravityEx", 10, EntityMoveXZGravityEx_GetClass}, // 137
    {"entityStateAnim2Stand", 9, EntityStateAnim2Stand_GetClass}, // 138
    {"entityStateAnim2TreadWater", 9, EntityStateAnim2TreadWater_GetClass}, // 139
    {"entityStateAttack", 9, EntityStateAttack_GetClass}, // 140
    {"entityStateAttackVehicle", 9, EntityStateAttackVehicle_GetClass}, // 141
    {"entityStateClimbPole", 9, EntityStateClimbPole_GetClass}, // 142
    {"entityStateCoast", 9, EntityStateCoast_GetClass}, // 143
    {"entityStateDialog", 9, EntityStateDialog_GetClass}, // 144
    {"entityStateDie", 9, EntityStateDie_GetClass}, // 145
    {"entityStateDisableGadgets", 9, EntityStateDisableGadgets_GetClass}, // 146
    {"entityStateDive", 9, EntityStateDive_GetClass}, // 147
    {"entityStateDizzy", 9, EntityStateDizzy_GetClass}, // 148
    {"entityStateDriveBuggy", 9, EntityStateDriveBuggy_GetClass}, // 149
    {"entityStateDriveVehicle", 9, EntityStateDriveVehicle_GetClass}, // 150
    {"entityStateEat", 9, EntityStateEat_GetClass}, // 151
    {"entityStateExplode", 9, EntityStateExplode_GetClass}, // 152
    {"entityStateFall", 9, EntityStateFall_GetClass}, // 153
    {"entityStateFlip", 9, EntityStateFlip_GetClass}, // 154
    {"entityStateFlipped", 9, EntityStateFlipped_GetClass}, // 155
    {"entityStateFly", 9, EntityStateFly_GetClass}, // 156
    {"entityStateFlyback", 9, EntityStateFlyback_GetClass}, // 157
    {"entityStateFlyStill", 9, EntityStateFlyStill_GetClass}, // 158
    {"entityStateFrozen", 9, EntityStateFrozen_GetClass}, // 159
    {"entityStateGetUp", 9, EntityStateGetUp_GetClass}, // 160
    {"entityStateHidden", 9, EntityStateHidden_GetClass}, // 161
    {"entityStateHit", 9, EntityStateHit_GetClass}, // 162
    {"entityStateHitFreeze", 9, EntityStateHitFreeze_GetClass}, // 163
    {"entityStateIdle", 9, EntityStateIdle_GetClass}, // 164
    {"entityStateIntoWater", 9, EntityStateIntoWater_GetClass}, // 165
    {"entityStateJump", 9, EntityStateJump_GetClass}, // 166
    {"entityStateJumpAtVehicle", 9, EntityStateJumpAtVehicle_GetClass}, // 167
    {"entityStateJumpSlam", 9, EntityStateJumpSlam_GetClass}, // 168
    {"entityStateKnockDown", 9, EntityStateKnockDown_GetClass}, // 169
    {"entityStateLedgeGrab", 9, EntityStateLedgeGrab_GetClass}, // 170
    {"entityStatePinballBumper", 9, EntityStatePinballBumper_GetClass}, // 171
    {"entityStatePush", 9, EntityStatePush_GetClass}, // 172
    {"entityStateReorient", 9, EntityStateReorient_GetClass}, // 173
    {"entityStateRolling", 9, EntityStateRolling_GetClass}, // 174
    {"entityStateSaveBlueprint", 9, EntityStateSaveBlueprint_GetClass}, // 175
    {"entityStateShoot", 9, EntityStateShoot_GetClass}, // 176
    {"entityStateSit", 9, EntityStateSit_GetClass}, // 177
    {"entityStateSkid", 9, EntityStateSkid_GetClass}, // 178
    {"entityStateSlide", 9, EntityStateSlide_GetClass}, // 179
    {"entityStateSpin", 9, EntityStateSpin_GetClass}, // 180
    {"entityStateStand", 9, EntityStateStand_GetClass}, // 181
    {"entityStateSuckOrBlow", 9, EntityStateSuckOrBlow_GetClass}, // 182
    {"entityStateSuckUp", 9, EntityStateSuckUp_GetClass}, // 183
    {"entityStateSummonVehicle", 9, EntityStateSummonVehicle_GetClass}, // 184
    {"entityStateSwim", 9, EntityStateSwim_GetClass}, // 185
    {"entityStateSwimStill", 9, EntityStateSwimStill_GetClass}, // 186
    {"entityStateSwimSurface", 9, EntityStateSwimSurface_GetClass}, // 187
    {"entityStateTakeOff", 9, EntityStateTakeOff_GetClass}, // 188
    {"entityStateTightRope", 9, EntityStateTightRope_GetClass}, // 189
    {"entityStateTreadWater", 9, EntityStateTreadWater_GetClass}, // 190
    {"entityStateTurn", 9, EntityStateTurn_GetClass}, // 191
    {"entityStateWalk", 9, EntityStateWalk_GetClass}, // 192
    {"entityStateWhirlwind", 9, EntityStateWhirlwind_GetClass}, // 193
    {"entityStateWrenchIt", 9, EntityStateWrenchIt_GetClass}, // 194
    {"entityStrategyBroomstick", 39, EntityStrategyBroomstick_GetClass}, // 195
    {"entityStrategyCoaster", 39, EntityStrategyCoaster_GetClass}, // 196
    {"entityStrategyCollector", 39, EntityStrategyCollector_GetClass}, // 197
    {"entityStrategyFatOaf", 39, EntityStrategyFatOaf_GetClass}, // 198
    {"entityStrategyFortress", 39, EntityStrategyFortress_GetClass}, // 199
    {"entityStrategyGruntbot", 39, EntityStrategyGruntbot_GetClass}, // 200
    {"entityStrategyGruntbotCharger", 200, EntityStrategyGruntbotCharger_GetClass}, // 201
    {"entityStrategyGruntbotExploder", 200, EntityStrategyGruntbotExploder_GetClass}, // 202
    {"entityStrategyGruntbotGoalkeeper", 200, EntityStrategyGruntbotGoalkeeper_GetClass}, // 203
    {"entityStrategyGruntbotJinjoCombat", 200, EntityStrategyGruntbotJinjoCombat_GetClass}, // 204
    {"entityStrategyGruntbotMrPatch", 207, EntityStrategyGruntbotMrPatch_GetClass}, // 205
    {"entityStrategyGruntbotMine", 200, EntityStrategyGruntbotMine_GetClass}, // 206
    {"entityStrategyGruntbotNudger", 200, EntityStrategyGruntbotNudger_GetClass}, // 207
    {"entityStrategyGruntbotRuster", 200, EntityStrategyGruntbotRuster_GetClass}, // 208
    {"entityStrategyGruntbotSaveOurStatue", 207, EntityStrategyGruntbotSaveOurStatue_GetClass}, // 209
    {"entityStrategyGruntbotScoffer", 200, EntityStrategyGruntbotScoffer_GetClass}, // 210
    {"entityStrategyGruntbotStealer", 200, EntityStrategyGruntbotStealer_GetClass}, // 211
    {"entityStrategyGruntbotSwallower", 200, EntityStrategyGruntbotSwallower_GetClass}, // 212
    {"entityStrategyGruntbotWeightModifier", 200, EntityStrategyGruntbotWeightModifier_GetClass}, // 213
    {"entityStrategyGrunty", 39, EntityStrategyGrunty_GetClass}, // 214
    {"entityStrategyGunner", 39, EntityStrategyGunner_GetClass}, // 215
    {"entityStrategyJinjo", 39, EntityStrategyJinjo_GetClass}, // 216
    {"entityStrategyJogger", 39, EntityStrategyJogger_GetClass}, // 217
    {"entityStrategyMinjo", 39, EntityStrategyMinjo_GetClass}, // 218
    {"entityStrategyNineBall", 39, EntityStrategyNineBall_GetClass}, // 219
    {"entityStrategyNPC", 39, EntityStrategyNPC_GetClass}, // 220
    {"entityStrategyPassenger", 39, EntityStrategyPassenger_GetClass}, // 221
    {"entityStrategyPlayer", 39, EntityStrategyPlayer_GetClass}, // 222
    {"entityStrategyPolice", 39, EntityStrategyPolice_GetClass}, // 223
    {"entityStrategyRacer", 39, EntityStrategyRacer_GetClass}, // 224
    {"entityStrategyRammer", 39, EntityStrategyRammer_GetClass}, // 225
    {"entityStrategySidekick", 39, EntityStrategySidekick_GetClass}, // 226
    {"entityStrategySpringBreak", 39, EntityStrategySpringBreak_GetClass}, // 227
    {"entityStrategySumo", 39, EntityStrategySumo_GetClass}, // 228
    {"entityStrategyTapOn", 39, EntityStrategyTapOn_GetClass}, // 229
    {"entityStrategyTestPathEngine", 39, EntityStrategyTestPathEngine_GetClass}, // 230
    {"entityStrategyTestPC", 39, EntityStrategyTestPC_GetClass}, // 231
    {"entityStrategyTownsfolk", 39, EntityStrategyTownsfolk_GetClass}, // 232
    {"entityPropsBanjolandClankerEye", 13, EntityPropsBanjolandClankerEye_GetClass}, // 233
    {"entityPropsBanjolandSecurityCamera", 13, EntityPropsBanjolandSecurityCamera_GetClass}, // 234
    {"entityAvatarBanjolandChristmasTreeLight", 13, EntityAvatarBanjolandChristmasTreeLight_GetClass}, // 235
    {"entityPropsCollectable", 13, EntityPropsCollectable_GetClass}, // 236
    {"entityPropsCPUChip", 13, EntityPropsCPUChip_GetClass}, // 237
    {"entityPropsCPUFanUnit", 2, EntityPropsCPUFanUnit_GetClass}, // 238
    {"entityPropsHover", 13, EntityPropsHover_GetClass}, // 239
    {"entityPropsJiggy", 13, EntityPropsJiggy_GetClass}, // 240
    {"entityPropsNuttyAcresCookingEgg", 13, EntityPropsNuttyAcresCookingEgg_GetClass}, // 241
    {"entityPropsNuttyAcresStatue", 13, EntityPropsNuttyAcresStatue_GetClass}, // 242
    {"entityPropsRespawner", 13, EntityPropsRespawner_GetClass}, // 243
    {"entityPropsTarget", 13, EntityPropsTarget_GetClass}, // 244
    {"entityPropsTerroriumGerm", 13, EntityPropsTerroriumGerm_GetClass}, // 245
    {"entityPropsTestTrackHurdle", 2, EntityPropsTestTrackHurdle_GetClass}, // 246
    {"entitySceneControlEditVehicle", 3, EntitySceneControlEditVehicle_GetClass}, // 247
    {"entitySceneControlFrontend", 3, EntitySceneControlFrontend_GetClass}, // 248
    {"entitySceneControlViewReplay", 3, EntitySceneControlViewReplay_GetClass}, // 249
    {"entityUiMainMenu", 12, EntityUiMainMenu_GetClass}, // 250
    {"entitySceneControlBanjoXCourseController", 3, EntitySceneControlBanjoXCourseController_GetClass}, // 251
    {"entitySceneControlBanjoXCredits", 3, EntitySceneControlBanjoXCredits_GetClass}, // 252
    {"entitySceneControlBanjoXGateController", 3, EntitySceneControlBanjoXGateController_GetClass}, // 253
    {"entitySceneControlBanjoXHouseInterior", 3, EntitySceneControlBanjoXHouseInterior_GetClass}, // 254
    {"entitySceneControlBanjoXKlungoPong", 3, EntitySceneControlBanjoXKlungoPong_GetClass}, // 255
    {"entitySceneControlBanjoXKlungosArcade", 3, EntitySceneControlBanjoXKlungosArcade_GetClass}, // 256
    {"entitySceneControlBanjoXKlungosDLC", 3, EntitySceneControlBanjoXKlungosDLC_GetClass}, // 257
    {"entitySceneControlBanjoXJinjoController", 3, EntitySceneControlBanjoXJinjoController_GetClass}, // 258
    {"entitySceneControlBanjoXPolice", 3, EntitySceneControlBanjoXPolice_GetClass}, // 259
    {"entitySceneControlBanjoXScriptLauncher", 3, EntitySceneControlBanjoXScriptLauncher_GetClass}, // 260
    {"entitySceneControlBanjoXShowDownTown", 3, EntitySceneControlBanjoXShowDownTown_GetClass}, // 261
    {"entitySceneControlBanjoXStartScreen", 3, EntitySceneControlBanjoXStartScreen_GetClass}, // 262
    {"entitySceneControlBanjoXStartScreenButtonHandler", 3,
     EntitySceneControlBanjoXStartScreenButtonHandler_GetClass}, // 263
    {"entitySceneControlBanjoXWater", 3, EntitySceneControlBanjoXWater_GetClass}, // 264
    {"entitySceneControlSpiralMountFatBanjo", 3, EntitySceneControlSpiralMountFatBanjo_GetClass}, // 265
    {"rope", 2, Rope_GetClass}, // 266
    {"vehicle", 2, Vehicle_GetClass}, // 267
    {"vehicleBlock", 1, VehicleBlock_GetClass}, // 268
    {"vehicleBlockAircushion", 268, VehicleBlockAircushion_GetClass}, // 269
    {"vehicleBlockBalloon", 268, VehicleBlockBalloon_GetClass}, // 270
    {"vehicleBlockContainer", 268, VehicleBlockContainer_GetClass}, // 271
    {"vehicleBlockEngine", 268, VehicleBlockEngine_GetClass}, // 272
    {"vehicleBlockJetEngine", 268, VehicleBlockJetEngine_GetClass}, // 273
    {"vehicleBlockSail", 268, VehicleBlockSail_GetClass}, // 274
    {"vehicleBlockSeat", 268, VehicleBlockSeat_GetClass}, // 275
    {"vehicleBlockTowbar", 268, VehicleBlockTowbar_GetClass}, // 276
    {"vehicleBlockVacomatic", 268, VehicleBlockVacomatic_GetClass}, // 277
    {"vehicleBlockWeapon", 268, VehicleBlockWeapon_GetClass}, // 278
    {"vehicleBlockWheel", 268, VehicleBlockWheel_GetClass}, // 279
    {"vehicleBlockWing", 268, VehicleBlockWing_GetClass}, // 280
    {"vehicleBlockStickyBall", 268, VehicleBlockStickyBall_GetClass}, // 281
    {"vehicleBlockGyroscope", 268, VehicleBlockGyroscope_GetClass}, // 282
    {"vehicleBlockEjectorSeat", 268, VehicleBlockEjectorSeat_GetClass}, // 283
    {"vehicleBlockLiquidSquirter", 268, VehicleBlockLiquidSquirter_GetClass}, // 284
    {"vehicleBlockReplenisher", 268, VehicleBlockReplenisher_GetClass}, // 285
    {"vehicleBlockChameleon", 268, VehicleBlockChameleon_GetClass}, // 286
    {"vehicleBlockRobofix", 268, VehicleBlockRobofix_GetClass}, // 287
    {"vehicleBlockSpecospy", 268, VehicleBlockSpecospy_GetClass}, // 288
    {"vehicleBlockAerial", 268, VehicleBlockAerial_GetClass}, // 289
    {"vehicleBlockHorn", 268, VehicleBlockHorn_GetClass}, // 290
    {"vehicleBlockStereo", 268, VehicleBlockStereo_GetClass}, // 291
    {"vehicleBlockEnergyShield", 268, vehicleBlockEnergyShield_GetClass}, // 292
    {"vehicleBlockSmokeSphere", 268, VehicleBlockSmokeSphere_GetClass}, // 293
    {"vehicleBlockSpring", 268, VehicleBlockSpring_GetClass}, // 294
    {"vehicleBlockBlower", 268, VehicleBlockBlower_GetClass}, // 295
    {"vehicleBlockSelfDestruct", 268, VehicleBlockSelfDestruct_GetClass}, // 296
    {"vehicleBlockArmour", 268, VehicleBlockArmour_GetClass}, // 297
    {"vehicleBlockRam", 268, VehicleBlockRam_GetClass}, // 298
    {"vehicleBlockDetacher", 268, VehicleBlockDetacher_GetClass}, // 299
    {"vehicleBlockAutopilot", 268, VehicleBlockAutopilot_GetClass}, // 300
    {"vehicleBlockWeight", 268, VehicleBlockWeight_GetClass}, // 301
    {"vehicleBlockRemoteControl", 268, VehicleBlockRemoteControl_GetClass}, // 302
    {"vehicleBlockSpotlight", 268, VehicleBlockSpotlight_GetClass}, // 303
    {"vehicleBlockLogOlympicTorch", 268, VehicleBlockLogOlympicTorch_GetClass}, // 304
    {"vehicleBlockBootInABox", 268, VehicleBlockBootInABox_GetClass}, // 305
    {"vehicleBlockBuffer", 268, VehicleBlockBuffer_GetClass}, // 306
    {"vehicleBlockSpoiler", 268, VehicleBlockSpoiler_GetClass}, // 307
    {"vehicleBlockConnector", 268, VehicleBlockConnector_GetClass}, // 308
    {"vehicleBlockAccessory", 268, VehicleBlockAccessory_GetClass}, // 309
    {"vehicleBlockFuel", 268, VehicleBlockFuel_GetClass}, // 310
    {"vehicleBlockAmmo", 268, VehicleBlockAmmo_GetClass}, // 311
};

const ObjectTypeBlock kGameObjectTypeBlock = {kGameObjectTypes, 276, 36, 312}; // 0x82147F68

// The block a type falls in: g_baseObjectTypeBlock, then g_gameObjectTypeBlock; null when neither holds it.
const ObjectTypeBlock* BlockFor(int32_t type)
{
    if (type >= g_baseObjectTypeBlock.first && type < g_baseObjectTypeBlock.end)
        return &g_baseObjectTypeBlock;
    const ObjectTypeBlock* const next = g_gameObjectTypeBlock;
    if (!next || type < next->first || type >= next->end)
        return nullptr;
    return next;
}
} // namespace

ObjectTypeBlock g_baseObjectTypeBlock = {kBaseObjectTypes, 36, 0, 36}; // 0x82D99434
const ObjectTypeBlock* g_gameObjectTypeBlock;                          // 0x82D99444

// 0x8236A4C8. Reads through a null block for a type neither holds.
const char* ObjectType_Name(int32_t type)
{
    const ObjectTypeBlock* const block = BlockFor(type);
    return block->entries[type - block->first].name;
}

// 0x82245AB8
int32_t ObjectType_Parent(int32_t type)
{
    const ObjectTypeBlock* const block = BlockFor(type);
    return block->entries[type - block->first].parent;
}

// 0x82245958. Runs the type's class getter; reads through a null block for a type neither holds.
const ObjectClass* ObjectType_Class(int32_t type)
{
    const ObjectTypeBlock* const block = BlockFor(type);
    return block->entries[type - block->first].getClass();
}

// 0x8236A528. strcmp on unsigned bytes.
int ObjectTypes_CompareNames(const void* a, const void* b)
{
    const auto* left = reinterpret_cast<const unsigned char*>(static_cast<const ObjectTypeIndexEntry*>(a)->name);
    const auto* right = reinterpret_cast<const unsigned char*>(static_cast<const ObjectTypeIndexEntry*>(b)->name);
    while (*left == *right)
    {
        if (*left == '\0')
            return 0;
        ++left;
        ++right;
    }
    return *left - *right;
}

// 0x8236A3B8. Links the second block, then indexes both blocks' names, sorted; unk08 is left as allocated.
void ObjectTypes_BuildIndex()
{
    g_gameObjectTypeBlock = &kGameObjectTypeBlock;
    const int32_t count = g_baseObjectTypeBlock.count + 276;
    auto* index = static_cast<ObjectTypeIndexEntry*>(Mem_Alloc(sizeof(ObjectTypeIndexEntry) * count));
    g_objectTypeIndex = index;

    ObjectTypeIndexEntry* out = index;
    for (int32_t i = 0; i < g_baseObjectTypeBlock.end - g_baseObjectTypeBlock.first; ++i, ++out)
    {
        out->name = g_baseObjectTypeBlock.entries[i].name;
        out->type = i;
    }
    for (int32_t i = 0; i < 276; ++i, ++out)
    {
        out->name = kGameObjectTypes[i].name;
        out->type = i + 36;
    }
    g_objectTypeIndexCount = count;
    std::qsort(index, count, sizeof(ObjectTypeIndexEntry), ObjectTypes_CompareNames);
}
