#ifndef PLUS_VEHICLE_H
#define PLUS_VEHICLE_H

// PLUS: /playas blimp | shuttle (PLUS.md). The player's car stays an ordinary car (physics, camera, weapons, HUD);
// only its drawing changes: a model from the game's data, scaled to the car, in place of the bricks, and no wheels or
// seated driver. Nothing here is read by the simulation. Without the switch every function does nothing.

class cLegoCar;
class cObject;

namespace PlusVehicle
{
extern cLegoCar* Car; // the car drawn as a vehicle, or 0

void Load(cLegoCar* p_car);   // at the end of a car's InitialiseObject
void Unload(cLegoCar* p_car); // at the start of its ShutDownObject

// From cGeneralMobileFadable::Render, only while Car is set. 1: the object has been dealt with, do not draw it.
int Draw(cObject* p_object);
} // namespace PlusVehicle

#endif // PLUS_VEHICLE_H
