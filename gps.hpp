#pragma once
#include <windows.h>
#include <optional>
#include "patrol/types.h"

namespace gps {
struct Point { float x, y; };
struct Position { float x, y, z; };
bool playerPosition(Position& out,std::optional<float>* heading=nullptr);
bool queueWeapon(Ped recipient,unsigned hash,unsigned rounds);
bool nameBlip(unsigned id,const char* label);
bool guardWorldText(); // see patrol/text-guard.hpp
enum class Action { Place, Clear, ClearIfAt, ToWaypoint, ToCoords };
enum class Result { Idle, Waiting, Set, Cleared, Moved, NoWaypoint, NoHeight, Unsupported, NotReady, Unconfirmed, TimedOut };
Result destinationHeight(Point p,float& z);
bool collisionFloor(Position probe,float& z);
std::optional<Position> landingStreamRequest();
float landingProbeHeight(Position request);
void confirmStreamFloor(Position request,float height);
bool validDestination(Position p);
std::optional<Point> activePin();
Result request(HWND game, Point destination, Action action=Action::Place, float z=0);
Result poll(float* confirmedZ=nullptr);
const wchar_t* description(Result result);
}

