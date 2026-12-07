// Sanity checks for the ported flight model, run outside Unreal:
//   g++ -std=c++17 -DGRIPEN_STANDALONE -I. -I../../Source/Gripen/Flight FlightTest.cpp ../../Source/Gripen/Flight/GripenFlightModel.cpp -o flighttest && ./flighttest
#include "GripenFlightModel.h"
#include <cstdio>

static int Fails = 0;
static void Check(bool ok, const char* what) { std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what); if (!ok) Fails++; }

static void Run(FGripenFlightModel& M, double Seconds, FGripenStickInput In, double GroundZ = 0) {
	FGripenEnvironment E; E.GroundZ = GroundZ;
	const double Dt = 1.0 / 240.0;
	for (double t = 0; t < Seconds && !M.State.bCrashed; t += Dt) { E.AltitudeMSL = M.State.Pos.Z; M.Step(Dt, In, E); M.AnimateSystems(Dt); }
}

int main() {
	// 1. Take-off: full dry power + afterburner, pull at 300 km/h
	{
		FGripenFlightModel M; M.ResetOnGround(FVector(0, 0, 0), FVector(1, 0, 0));
		M.State.Throttle = 1.0;
		Run(M, 6, {});
		double v = M.State.Vel.Size() * 3.6;
		std::printf("     after 6 s roll: %.0f km/h, landed=%d\n", v, M.State.bLanded);
		Check(M.State.bLanded && v > 150 && v < 400, "accelerates on runway and stays on the ground without pulling");
		FGripenStickInput pull; pull.Pitch = 0.5;
		Run(M, 15, pull);
		std::printf("     after pull: alt %.0f m, %.0f km/h, crashed=%d\n", M.State.Pos.Z, M.State.Vel.Size() * 3.6, M.State.bCrashed);
		Check(!M.State.bCrashed && !M.State.bLanded && M.State.Pos.Z > 100, "lifts off and climbs");
	}
	// 2. Cruise at 4000 m with neutral stick: should hold roughly level (FBW holds 1 G)
	{
		FGripenFlightModel M; M.ResetInAir(FVector(0, 0, 4000), FVector(1, 0, 0), 240); M.State.Throttle = 0.7;
		Run(M, 30, {});
		std::printf("     cruise: alt %.0f m, %.0f km/h, pitch %.1f deg\n", M.State.Pos.Z, M.State.Vel.Size() * 3.6, std::asin(M.State.Fwd.Z) * 57.3);
		Check(std::fabs(M.State.Pos.Z - 4000) < 600 && !M.State.bCrashed, "neutral stick holds altitude within 600 m over 30 s");
	}
	// 3. Roll right with D: right wing goes down, heading turns right (+Y)
	{
		FGripenFlightModel M; M.ResetInAir(FVector(0, 0, 4000), FVector(1, 0, 0), 240); M.State.Throttle = 0.8;
		FGripenStickInput r; r.Roll = 1; Run(M, 0.3, r);
		Check(M.State.Right.Z < -0.1, "positive roll input lowers the right wing");
		FGripenStickInput turn; turn.Pitch = 0.4; Run(M, 5, turn);
		Check(M.State.Vel.Y > 20, "banked right + pull turns towards +Y (right)");
	}
	// 4. Full pull gives about 8-9 G at speed
	{
		FGripenFlightModel M; M.ResetInAir(FVector(0, 0, 3000), FVector(1, 0, 0), 300); M.State.Throttle = 1;
		FGripenStickInput p; p.Pitch = 1; double maxNz = 0;
		FGripenEnvironment E; E.GroundZ = 0;
		for (int i = 0; i < 240; i++) { E.AltitudeMSL = M.State.Pos.Z; M.Step(1.0 / 240, p, E); maxNz = std::max(maxNz, M.State.Nz); }
		std::printf("     max G: %.1f\n", maxNz);
		Check(maxNz > 7 && maxNz < 10, "full pull reaches about 8 G");
	}
	// 5. Gentle landing with gear down is OK, gear up crashes
	{
		FGripenFlightModel M; M.ResetInAir(FVector(0, 0, 3), FVector(1, 0, 0), 75); M.State.Gear = M.State.GearTarget = 1; M.State.Throttle = 0.3; M.State.Vel.Z = -2;
		M.State.Fwd = FVector(1, 0, 0.12).GetSafeNormal(); M.State.Up = FVector(-0.12, 0, 1).GetSafeNormal(); M.State.Right = FVector(0, 1, 0);
		Run(M, 2, {});
		Check(M.State.bLanded && !M.State.bCrashed, "gentle touchdown with gear down lands");
		FGripenFlightModel N; N.ResetInAir(FVector(0, 0, 3), FVector(1, 0, 0), 75); N.State.Vel.Z = -2;
		Run(N, 2, {});
		Check(N.State.bCrashed && N.CrashReason == EGripenCrashReason::GearUp, "touchdown with gear up crashes");
	}
	// 6. Supersonic at altitude in full afterburner
	{
		FGripenFlightModel M; M.ResetInAir(FVector(0, 0, 11000), FVector(1, 0, 0), 280); M.State.Throttle = 1;
		Run(M, 240, {});
		std::printf("     after 4 min AB at 11 km: Mach %.2f, fuel %.0f kg\n", M.State.Mach, M.State.Fuel);
		Check(M.State.Mach > 1.2, "goes supersonic at 11 km in afterburner");
	}
	std::printf(Fails ? "\n%d check(s) failed\n" : "\nall checks passed\n", Fails);
	return Fails ? 1 : 0;
}
