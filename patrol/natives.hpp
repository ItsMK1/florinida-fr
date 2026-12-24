// Selected ViceHook SDK declarations. See ViceHook-LICENSE.txt.
#pragma once
#include "bridge.hpp"
namespace api {
// Preserve SDK BOOL signatures while decoding the game's bool return byte.
// ViceHook result cells may retain unrelated bytes above the low byte.
	static inline BOOL IS_ENTITY_ON_SCREEN(Entity p0) { return vh::invoke<bool>(0x272487E09EC3EA2Aull, p0); }
	static inline void TASK_TURN_PED_TO_FACE_ENTITY(Entity p0, Entity p1, int p2, float p3, float p4, float p5) { vh::invoke<void>(0xEEACAC53A52DC2BFull, p0, p1, p2, p3, p4, p5); }
	static inline Vector3 GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(Entity p0, Vector3 p1) { return vh::invoke<Vector3>(0xD3651963B68394E5ull, p0, p1); }
	static inline Hash GET_ENTITY_MODEL(Entity p0) { return vh::invoke<Hash>(0x6DEF2C9A2589560Cull, p0); }
	static inline void BRING_VEHICLE_TO_HALT(Entity p0, float p1, int p2, BOOL p3, BOOL p4) { vh::invoke<void>(0x61CD95DFD9F4170Full, p0, p1, p2, p3, p4); }
	static inline float GET_ENTITY_SPEED(Entity p0) { return vh::invoke<float>(0x5ACC207E04945AEFull, p0); }
	static inline void GET_STREET_NAME_AT_COORD(Vector3 p0, Any p1, Any p2) { vh::invoke<void>(0x4B3E1B3FD14BEF8Dull, p0, p1, p2); }
	static inline BOOL HAS_ENTITY_CLEAR_LOS_TO_ENTITY(Entity p0, Entity p1, BOOL p2, BOOL p3) { return vh::invoke<bool>(0xD2DC5E5303200848ull, p0, p1, p2, p3); }
	static inline void TASK_VEHICLE_DRIVE_TO_COORD(Entity p0, Entity p1, Vector3 p2, float p3, int p4, Hash p5, int p6, float p7, float p8) { vh::invoke<void>(0x9A6288581D5D55D0ull, p0, p1, p2, p3, p4, p5, p6, p7, p8); }
	static inline void _GIVE_WEAPON_COLLECTION_TO_PED(Entity p0, Hash p1, Hash p2) { vh::invoke<void>(0x338DA2FB7665FB50ull, p0, p1, p2); }
	static inline BOOL IS_PED_ARMED(Entity p0, int p1) { return vh::invoke<BOOL>(0xF5C1568E3496F097ull, p0, p1); }
	static inline void SET_IK_TARGET(Entity p0, int p1, Entity p2, int p3, Vector3 p4, int p5, int p6, int p7) { vh::invoke<void>(0x903113263CD8863Eull, p0, p1, p2, p3, p4, p5, p6, p7); }
	static inline Vector3 GET_WORLD_POSITION_OF_ENTITY_BONE(Entity p0, int p1) { return vh::invoke<Vector3>(0xCB97E35A7D305AF1ull, p0, p1); }
	static inline int GET_ENTITY_BONE_INDEX_BY_NAME(Entity p0, int p1) { return vh::invoke<int>(0x3893EDB145357016ull, p0, p1); }
	static inline int IS_PED_BEING_ARRESTED(Entity p0) { return vh::invoke<int>(0xBA0129776F5F60C5ull, p0); }
	static inline void TASK_VEHICLE_DRIVE_WANDER(Entity p0, Entity p1, float p2, Hash p3, BOOL p4) { vh::invoke<void>(0x62CC82FFB7FEBD6Aull, p0, p1, p2, p3, p4); }
	static inline int GET_INTERIOR_AT_COORDS(Vector3 p0) { return vh::invoke<int>(0xA3B96F8F322C9361ull, p0); }
	static inline int GET_INTERIOR_FROM_ENTITY(Entity p0) { return vh::invoke<int>(0xA89B909E4BE89767ull, p0); }
	static inline void TASK_COMBAT_PED(Entity p0, Entity p1, Hash p2, int p3, int p4, int p5) { vh::invoke<void>(0xF8453B7B0E991B7Bull, p0, p1, p2, p3, p4, p5); }
	static inline void SET_VEHICLE_AS_NO_LONGER_NEEDED(Any p0) { vh::invoke<void>(0xBE729DC69D64058Bull, p0); }
	static inline BOOL GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(Vector3 p0, Any p1, Any p2, int p3, float p4, BOOL p5) { return vh::invoke<bool>(0x34DBCCABDC3002B3ull, p0, p1, p2, p3, p4, p5); }
	static inline void ATTACH_ENTITY_TO_ENTITY(Entity p0, Entity p1, int p2, Vector3 p3, Vector3 p4, BOOL p5, BOOL p6, BOOL p7, BOOL p8, int p9) { vh::invoke<void>(0x54F86920946442C7ull, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9); }
	static inline void DETACH_ENTITY(Entity p0, BOOL p1, BOOL p2) { vh::invoke<void>(0x4071352C9B321629ull, p0, p1, p2); }
	static inline BOOL DOES_ENTITY_EXIST(Entity p0) { return vh::invoke<bool>(0xD1F0E9882BD42914ull, p0); }
	static inline BOOL IS_ENTITY_DEAD(Entity entity) { return vh::invoke<bool>(0x18AFB44582A4E077ull,entity); }
	static inline void TASK_PAUSE(Ped ped,int durationMs) { vh::invoke<void>(0x4F356FBD18C5D992ull,ped,durationMs); }
	static inline Vector3 GET_ENTITY_COORDS(Entity p0, BOOL p1) { return vh::invoke<Vector3>(0x6C660BB25792A0F9ull, p0, p1); }
	static inline float GET_ENTITY_HEADING(Entity p0) { return vh::invoke<float>(0x91D0AAF83DCF226Aull, p0); }
	static inline Vector3 GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(Entity p0, Vector3 p1) { return vh::invoke<Vector3>(0x4F1ED7B7E7660CD7ull, p0, p1); }
	static inline BOOL IS_ENTITY_ATTACHED_TO_ENTITY(Entity p0, Entity p1) { return vh::invoke<bool>(0x6B68FAC1EAB5C3ADull, p0, p1); }
	static inline BOOL IS_ENTITY_A_MISSION_ENTITY(Entity p0) { return vh::invoke<bool>(0xB24B442EEC7E6F09ull, p0); }
	static inline BOOL IS_ENTITY_A_PED(Entity p0) { return vh::invoke<bool>(0xD225B15A307E896Eull, p0); }
	static inline BOOL DOES_BLIP_EXIST(int p0) { return vh::invoke<bool>(0xBF7F4C4E327D05E8ull, p0); }
	static inline void REMOVE_BLIP(Any p0) { vh::invoke<void>(0xB8555AB50D3C3625ull, p0); }
	static inline void SET_BLIP_SPRITE(int p0, Hash p1, BOOL p2) { vh::invoke<void>(0xF812ADA38B08B2CDull, p0, p1, p2); }
	static inline int BLIP_ADD_FOR_COORDS(Hash p0, Vector3 p1) { return vh::invoke<int>(0x09692FFDAAB262ACull, p0, p1); }
	// 0.8.0 optional map styling (VISE natives.1.0.2.1.json: i32,b,u32->b and i32,f32->b). Check exists() first.
	static constexpr uint64_t MAP_BLIP_OVERRIDE_COLOUR_ID=0xB8122E322D15FD34ull, HUD_SET_BLIP_SCALE_ID=0x84D05DA82C78BBE9ull;
	static inline BOOL BLIP_OVERRIDE_COLOUR(int p0, BOOL p1, Hash p2) { return vh::invoke<bool>(MAP_BLIP_OVERRIDE_COLOUR_ID, p0, p1, p2); }
	static inline BOOL SET_BLIP_SCALE(int p0, float p1) { return vh::invoke<bool>(HUD_SET_BLIP_SCALE_ID, p0, p1); }
	static inline BOOL GET_CLOSEST_PED(Vector3 p0, float p1, BOOL p2, BOOL p3, Any p4, BOOL p5, BOOL p6, BOOL p7, BOOL p8) { return vh::invoke<bool>(0x58807E9B3CC54789ull, p0, p1, p2, p3, p4, p5, p6, p7, p8); }
	static inline Entity GET_VEHICLE_PED_IS_USING(Entity p0, BOOL p1) { return vh::invoke<Entity>(0xE5D157829F6B52FEull, p0, p1); }
	static inline BOOL IS_PED_A_PLAYER(Entity p0) { return vh::invoke<bool>(0x73934974EDACB3CBull, p0); }
	static inline BOOL IS_PED_DEAD_OR_DYING(Entity p0, BOOL p1) { return vh::invoke<bool>(0x7736AFC7CCE82124ull, p0, p1); }
	static inline BOOL IS_PED_HUMAN(Entity p0) { return vh::invoke<bool>(0x566D8862467FF9E2ull, p0); }
	static inline BOOL IS_PED_ON_FOOT(Entity p0) { return vh::invoke<bool>(0x4C80A64DFE011982ull, p0); }
	static inline void SET_PED_INTO_VEHICLE(Entity p0, Entity p1, int p2) { vh::invoke<void>(0x61E3F9C208A4F29Dull, p0, p1, p2); }
	static inline Entity PLAYER_PED_ID() { return vh::invoke<Entity>(0x6471F11FF69D8A77ull); }
	static inline void CLEAR_PED_TASKS(Entity p0, BOOL p1, BOOL p2) { vh::invoke<void>(0xE9500D321E10C3EDull, p0, p1, p2); }
	static inline BOOL IS_PED_CUFFED(Entity p0) { return vh::invoke<bool>(0x436EF97A8B1AA64Cull, p0); }
	static inline void TASK_ARREST_PED(Entity p0, Entity p1) { vh::invoke<void>(0xE87A8D4E0C465875ull, p0, p1); }
	static inline void TASK_FLEE_PED(Entity p0, Entity p1, int p2, int p3) { vh::invoke<void>(0x9202831602BAE8A5ull, p0, p1, p2, p3); }
	static inline void TASK_HANDS_UP(Entity p0, int p1, Entity p2, int p3, int p4) { vh::invoke<void>(0x865806EF0D154CE6ull, p0, p1, p2, p3, p4); }
	static inline void TASK_LEAVE_VEHICLE(Entity p0, Entity p1, int p2, Entity p3, Any p4, int p5) { vh::invoke<void>(0x5B6F41FD2C24319Eull, p0, p1, p2, p3, p4, p5); }
	static inline void TASK_WANDER_STANDARD(Entity p0, float p1, int p2) { vh::invoke<void>(0xD8B095E444631F88ull, p0, p1, p2); }
	static inline void UNCUFF_PED(Entity p0) { vh::invoke<void>(0x707803B098BF90D3ull, p0); }

	static inline Entity GET_PED_IN_VEHICLE_SEAT(Entity p0, int p1) { return vh::invoke<Entity>(0x8F49AC9944BF22DDull, p0, p1); }
	static inline int GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(Entity p0) { return vh::invoke<int>(0xEA19D1F9563AA0E3ull, p0); }
	static inline BOOL IS_VEHICLE_SEAT_FREE(Entity p0, int p1) { return vh::invoke<bool>(0x355B131B1FAD3E4Eull, p0, p1); }
	static inline BOOL GET_MAX_AMMO(Entity p0, Any p1, Hash p2) { return vh::invoke<BOOL>(0x85DF36CC23E9EDD3ull, p0, p1, p2); }
	static inline int GET_PED_AMMO_BY_TYPE(Entity p0, Hash p1) { return vh::invoke<int>(0xAA86B93EC62DDFCEull, p0, p1); }
	static inline Hash GET_PED_AMMO_TYPE_FROM_WEAPON(Entity p0, Hash p1) { return vh::invoke<Hash>(0xCD94608B80152C74ull, p0, p1); }
	static inline BOOL HAS_PED_GOT_WEAPON(Entity p0, Hash p1, int p2, BOOL p3) { return vh::invoke<BOOL>(0x770BD74372134FD0ull, p0, p1, p2, p3); }
	static inline BOOL IS_WEAPON_VALID(Hash p0) { return vh::invoke<BOOL>(0xA30CCB4C6C838EE9ull, p0); }
	static inline void SET_PED_AMMO_BY_TYPE(Entity p0, Hash p1, int p2, Hash p3) { vh::invoke<void>(0xEE189281A02E1E0Full, p0, p1, p2, p3); }
}
