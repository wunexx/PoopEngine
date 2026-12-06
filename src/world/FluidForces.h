#pragma once

#include "FluidRegions.h"
#include "RigidBody.h"
#include "Simulation.h"

void ApplyFluidPressure(RigidBody& rb, Simulation& sim, const FluidRegions& regions);
void ApplyFluidResistance(RigidBody& rb, float dt);
