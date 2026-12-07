// Gripen flight model, ported from the original web game (stepFlight in gripen.html).
//
// Plain C++ on purpose: no UObject, no engine state. The pawn owns one of these and
// feeds it input and the ground height each frame. That keeps the physics easy to
// test outside the editor (see Tools/FlightTest).
//
// Units and axes: SI units (metres, seconds, kilograms, newtons, radians).
// Vectors are in Unreal world axes (X, Y, Z with Z up) but in METRES, not centimetres.

#pragma once

#if defined(GRIPEN_STANDALONE)
#include "StandaloneMath.h"
#else
#include "CoreMinimal.h"
#endif

/** Per-aircraft constants. Defaults are the JAS 39 Gripen E values from the old game. */
struct FGripenAircraftParams
{
	double EmptyMass = 8000.0;      // kg (m0)
	double FuelMax = 3000.0;        // kg
	double ThrustDry = 62000.0;     // N, military power (Td)
	double ThrustAB = 98000.0;      // N, full afterburner (Tab)
	double WingArea = 30.0;         // m^2 (S)
	double DragScale = 1.0;         // multiplies zero-lift drag (cd)
	double MachMax = 2.02;          // drag rises sharply above this
	double FuelFlowScale = 1.0;     // sfc
	double StoreMass = 1300.0;      // kg of weapons when stores are carried (sm)
	double StoreDrag = 0.007;       // extra CD with stores (sd)
	double NzPositive = 8.0;        // G at full pull (nzp)
	double NzNegative = 4.0;        // G at full push (nzn)
	double PitchGain = 1.0;         // pr
	double RollGain = 1.0;          // roll
	double RateTau = 0.08;          // s, how quickly body rates follow the command (tau)
	double GearHeight = 2.05;       // m, from ground to the aircraft origin on its wheels (gh)
	double RotateSpeed = 55.0;      // m/s, nose wheel lifts above this (vr)
	double MaxGroundPitch = 0.24;   // rad, tail strike limit while rolling (ptMax)
};

/** Pilot input after smoothing. All in -1..1. */
struct FGripenStickInput
{
	double Pitch = 0.0;  // + pulls (nose up)
	double Roll = 0.0;   // + rolls right
	double Yaw = 0.0;    // + yaws right (rudder)
};

/** Complete simulated state of one aircraft. */
struct FGripenFlightState
{
	// Kinematics (metres, Unreal axes)
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	FVector Acc = FVector::ZeroVector;
	FVector Fwd = FVector(1, 0, 0);
	FVector Right = FVector(0, 1, 0);
	FVector Up = FVector(0, 0, 1);

	// Body rates, rad/s, after first-order lag
	double PitchRate = 0.0;  // + nose up
	double YawRate = 0.0;    // + nose right
	double RollRate = 0.0;   // + right wing down

	// Controls
	double Throttle = 0.0;  // 0..1, above 0.85 is afterburner
	double Fuel = 3000.0;   // kg
	double Gear = 1.0;      // 0 = up, 1 = down (animated)
	double GearTarget = 1.0;
	double Brake = 0.0;     // airbrakes / wheel brakes, 0..1 (animated)
	double BrakeTarget = 0.0;
	bool bStores = false;   // weapons carried (adds mass and drag)

	// Ground contact
	bool bLanded = true;
	bool bCrashed = false;
	double LastGroundZ = 0.0;
	bool bHasLastGround = false;
	double TouchdownSinkRate = 0.0;  // m/s at the last touchdown

	// Derived values for the HUD
	double Alpha = 0.0;   // rad
	double Beta = 0.0;    // rad
	double Mach = 0.0;
	double Qbar = 0.0;    // Pa
	double Nz = 1.0;      // G
	double AbFrac = 0.0;  // 0..1 afterburner
	double Thrust = 0.0;  // N
	bool bStallWarning = false;
};

/** Environment the pawn measures each frame and hands to the model. */
struct FGripenEnvironment
{
	double GroundZ = -1.0e9;    // world Z of the ground under the aircraft (m)
	double AltitudeMSL = 0.0;   // for air density and speed of sound (m)
	FVector Wind = FVector::ZeroVector;  // m/s
	bool bLandingAssist = true; // "Landningshj\u00E4lp: Normal" from the old settings (wider touchdown limits)
};

/** Why the last crash happened (for the HUD). */
enum class EGripenCrashReason : uint8
{
	None,
	HardLanding,
	GearUp,
	Terrain,
	TailStrike
};

class FGripenFlightModel
{
public:
	FGripenAircraftParams Params;
	FGripenFlightState State;
	EGripenCrashReason CrashReason = EGripenCrashReason::None;

	static constexpr double G0 = 9.81;
	static constexpr double AlphaLimit = 26.0 * (3.14159265358979323846 / 180.0);

	/** Puts the aircraft on the ground, standing still, nose along Heading (unit vector, horizontal). */
	void ResetOnGround(const FVector& PosOnGround, const FVector& Heading);

	/** Puts the aircraft in the air at a given speed, wings level. */
	void ResetInAir(const FVector& Pos, const FVector& Heading, double Speed);

	/** Advances the physics by Dt seconds. The old game ran 4 substeps per frame; the pawn does the same. */
	void Step(double Dt, const FGripenStickInput& In, const FGripenEnvironment& Env);

	/** Animates gear and brakes towards their targets. Call once per frame. */
	void AnimateSystems(double Dt);

	/** Old-game lift curve: linear to 0.48 rad, then a soft stall. */
	static double LiftCoefficient(double Alpha);

	/** Zero-lift drag with a transonic rise. */
	double ZeroLiftDrag(double Mach) const;

	double TotalMass() const { return Params.EmptyMass + State.Fuel + (State.bStores ? Params.StoreMass : 0.0); }

private:
	void Crash(EGripenCrashReason Reason);
	void Orthonormalize();
};
