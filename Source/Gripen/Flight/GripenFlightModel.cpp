#include "GripenFlightModel.h"

namespace
{
	double ClampD(double V, double Lo, double Hi) { return V < Lo ? Lo : (V > Hi ? Hi : V); }
}

void FGripenFlightModel::ResetOnGround(const FVector& PosOnGround, const FVector& Heading)
{
	State = FGripenFlightState();
	State.Fwd = FVector(Heading.X, Heading.Y, 0.0).GetSafeNormal();
	State.Up = FVector(0, 0, 1);
	State.Right = FVector::CrossProduct(State.Up, State.Fwd).GetSafeNormal();
	State.Pos = PosOnGround + FVector(0, 0, Params.GearHeight - 0.02);
	State.Fuel = Params.FuelMax;
	State.Throttle = 0.0;
	State.Gear = State.GearTarget = 1.0;
	State.bLanded = true;
	CrashReason = EGripenCrashReason::None;
}

void FGripenFlightModel::ResetInAir(const FVector& Pos, const FVector& Heading, double Speed)
{
	State = FGripenFlightState();
	State.Fwd = FVector(Heading.X, Heading.Y, 0.0).GetSafeNormal();
	State.Up = FVector(0, 0, 1);
	State.Right = FVector::CrossProduct(State.Up, State.Fwd).GetSafeNormal();
	State.Pos = Pos;
	State.Vel = State.Fwd * Speed;
	State.Fuel = Params.FuelMax;
	State.Throttle = 0.7;
	State.Gear = State.GearTarget = 0.0;
	State.bLanded = false;
	CrashReason = EGripenCrashReason::None;
}

double FGripenFlightModel::LiftCoefficient(double A)
{
	const double S = A < 0 ? -1.0 : 1.0;
	const double X = A < 0 ? -A : A;
	if (X < 0.48)
	{
		return 3.5 * A;
	}
	const double Post = 3.5 * 0.48 - (X - 0.48) * 2.2;
	return S * (Post > 0.55 ? Post : 0.55);
}

double FGripenFlightModel::ZeroLiftDrag(double M) const
{
	if (M < 0.85) return 0.019;
	if (M < 1.05) return 0.019 + (M - 0.85) / 0.2 * 0.024;
	const double Super = 0.043 - (M - 1.05) * 0.012;
	return (Super > 0.026 ? Super : 0.026) + FMath::Max(0.0, M - Params.MachMax) * 0.25;
}

void FGripenFlightModel::Crash(EGripenCrashReason Reason)
{
	if (State.bCrashed) return;
	State.bCrashed = true;
	State.Vel = FVector::ZeroVector;
	CrashReason = Reason;
}

void FGripenFlightModel::Orthonormalize()
{
	State.Fwd = State.Fwd.GetSafeNormal();
	State.Right = FVector::CrossProduct(State.Up, State.Fwd).GetSafeNormal();
	State.Up = FVector::CrossProduct(State.Fwd, State.Right).GetSafeNormal();
}

void FGripenFlightModel::AnimateSystems(double Dt)
{
	// Gear cannot come up while the wheels carry the aircraft.
	if (State.bLanded) State.GearTarget = 1.0;
	State.Gear += (State.GearTarget - State.Gear) * FMath::Min(1.0, Dt * 0.6);
	State.Brake += (State.BrakeTarget - State.Brake) * FMath::Min(1.0, Dt * 2.5);
}

void FGripenFlightModel::Step(double Dt, const FGripenStickInput& In, const FGripenEnvironment& Env)
{
	FGripenFlightState& St = State;
	if (St.bCrashed || Dt <= 0.0) return;

	const FVector& Fwd = St.Fwd;
	const FVector& Up = St.Up;
	const FVector& Rt = St.Right;

	// Atmosphere (same simple model as the old game)
	const double H = FMath::Max(Env.AltitudeMSL, 0.0);
	const double Rho = 1.225 * FMath::Exp(-H / 8500.0);
	const double SoundSpeed = FMath::Max(295.0, 340.3 - 0.0041 * H);

	// Air-relative velocity
	FVector Va = St.Vel;
	if (!St.bLanded) Va -= Env.Wind;
	const double V = FMath::Max(Va.Size(), 1.0);
	const FVector VDir = Va / V;

	const double U = FVector::DotProduct(Va, Fwd);
	const double Side = FVector::DotProduct(Va, Rt);
	const double W = FVector::DotProduct(Va, Up);
	St.Alpha = FMath::Atan2(-W, U);
	St.Beta = FMath::Atan2(Side, U);
	St.Mach = V / SoundSpeed;

	const double Qbar = 0.5 * Rho * V * V;
	St.Qbar = Qbar;
	const double S = Params.WingArea;
	const double Mass = TotalMass();

	// Aerodynamic coefficients
	const double CL = LiftCoefficient(St.Alpha);
	const double Ki = St.Mach < 0.9 ? 0.11 : 0.2;
	const double CD = ZeroLiftDrag(St.Mach) * Params.DragScale + Ki * CL * CL + St.Gear * 0.018 + St.Brake * 0.07
		+ (St.bStores ? Params.StoreDrag : 0.0) + FMath::Max(0.0, FMath::Abs(St.Beta) * 0.5);

	// Forces
	FVector F(0.0, 0.0, -Mass * G0);
	FVector LiftDir = Up - VDir * FVector::DotProduct(Up, VDir);
	if (LiftDir.SizeSquared() > 1e-8) LiftDir = LiftDir.GetSafeNormal();
	F += LiftDir * (Qbar * S * CL);
	F -= VDir * (Qbar * S * CD);
	F -= Rt * (Qbar * S * 0.9 * St.Beta);

	// Engine: dry thrust up to 85 % throttle, afterburner (EBK) above that
	double T = 0.0;
	const double Th = St.Throttle;
	St.AbFrac = Th > 0.85 ? (Th - 0.85) / 0.15 : 0.0;
	if (St.Fuel > 0.0)
	{
		const double Lapse = FMath::Pow(Rho / 1.225, 0.8) * (1.0 + (0.3 + 0.06 * St.AbFrac) * FMath::Min(St.Mach, 2.1));
		const double Base = Th <= 0.85 ? Params.ThrustDry * (Th / 0.85) : Params.ThrustDry + (Params.ThrustAB - Params.ThrustDry) * St.AbFrac;
		T = Base * Lapse;
		const double Flow = 0.25 + 0.85 * FMath::Min(Th, 0.85) / 0.85 + 2.6 * St.AbFrac;
		St.Fuel = FMath::Max(0.0, St.Fuel - Dt * Params.FuelFlowScale * Flow * ClampD(Lapse / 1.24, 0.35, 1.6));
	}
	St.Thrust = T;
	F += Fwd * T;

	// Integrate translation
	const FVector Acc = F / Mass;
	St.Acc = Acc;
	St.Vel += Acc * Dt;
	St.Pos += St.Vel * Dt;
	St.Nz = (FVector::DotProduct(Acc, Up) + G0 * Up.Z) / G0;

	// Fly-by-wire: the stick commands G, the model works out the rates to get there
	const double Vc = FMath::Max(V, 40.0);
	const double AccAlongV = FVector::DotProduct(Acc, VDir);
	const double APerpUp = FVector::DotProduct(Acc, Up) - AccAlongV * FVector::DotProduct(VDir, Up);
	const double APerpRt = FVector::DotProduct(Acc, Rt) - AccAlongV * FVector::DotProduct(VDir, Rt);
	const double NzCmd = In.Pitch >= 0 ? 1.0 + In.Pitch * Params.NzPositive : 1.0 + In.Pitch * Params.NzNegative;
	const double CLReq = NzCmd * Mass * G0 / (FMath::Max(Qbar, 300.0) * S);
	const double AlphaReq = ClampD(CLReq / 3.5, -0.17, AlphaLimit);
	St.bStallWarning = !St.bLanded && CLReq / 3.5 > AlphaLimit * 0.98 && V < 110.0;
	const double RollEff = ClampD(Qbar / 14000.0, 0.12, 1.0);

	double PitchCmd = ClampD(APerpUp / Vc + 4.5 * Params.PitchGain * (AlphaReq - St.Alpha), -1.5, 1.5);
	double RollCmd = In.Roll * 4.2 * RollEff * Params.RollGain;
	double YawCmd = ClampD(APerpRt / Vc + 3.5 * St.Beta + In.Yaw * 0.38 * RollEff, -1.0, 1.0);

	if (St.bLanded)
	{
		// On the wheels: nose wheel steering, rotation above Vr, wings held level
		const double Pt = FMath::Asin(ClampD(Fwd.Z, -1.0, 1.0));
		PitchCmd = (V > Params.RotateSpeed ? FMath::Max(0.0, In.Pitch) * 0.22 : 0.0)
			- (Pt > 0.02 && In.Pitch <= 0 ? 0.2 : 0.0)
			- (Pt < 0 ? Pt * 2.0 : 0.0);
		if (Pt > Params.MaxGroundPitch && PitchCmd > 0) PitchCmd = 0.0;
		YawCmd = In.Yaw * ClampD(V / 25.0, 0.15, 0.6) + In.Roll * 0.15 * ClampD(V / 25.0, 0.0, 1.0) * (V < 70.0 ? 1.0 : 0.0);
		RollCmd = Rt.Z * 3.0;
	}

	const double K = 1.0 - FMath::Exp(-Dt / Params.RateTau);
	St.PitchRate += (PitchCmd - St.PitchRate) * K;
	St.YawRate += (YawCmd - St.YawRate) * K;
	St.RollRate += (RollCmd - St.RollRate) * K;

	// Integrate rotation directly on the body axes (independent of quaternion handedness)
	const FVector NewFwd = Fwd + (Up * St.PitchRate + Rt * St.YawRate) * Dt;
	const FVector NewUp = Up + (Rt * St.RollRate - Fwd * St.PitchRate) * Dt;
	St.Fwd = NewFwd;
	St.Up = NewUp;
	Orthonormalize();

	// Ground contact
	const double Gh = Env.GroundZ;
	if (St.bLanded && St.bHasLastGround && FMath::Abs(Gh - St.LastGroundZ) > 0.25)
	{
		St.Pos.Z += Gh - St.LastGroundZ;  // follow terrain steps while rolling
	}
	St.LastGroundZ = Gh;
	St.bHasLastGround = true;

	const double GH = Params.GearHeight;
	const bool bTouching = St.Pos.Z - Gh < GH || (St.bLanded && V < 45.0 && St.Vel.Z < 3.0 && St.Pos.Z - Gh < GH + 1.2);
	if (bTouching)
	{
		const double Pitch = FMath::Asin(ClampD(St.Fwd.Z, -1.0, 1.0));
		const double Roll = FMath::Abs(FMath::Atan2(St.Right.Z, St.Up.Z));
		const bool AS = Env.bLandingAssist;
		const bool bGearOk = St.Gear > 0.95;
		const bool bAttitudeOk = St.Vel.Z > (AS ? -8.0 : -6.0) && Pitch > (AS ? -0.16 : -0.1) && Pitch < (AS ? 0.56 : 0.46) && Roll < (AS ? 0.42 : 0.25);
		if (bGearOk && bAttitudeOk)
		{
			if (!St.bLanded) St.TouchdownSinkRate = -St.Vel.Z;
			St.bLanded = true;
			St.Pos.Z = Gh + GH;
			St.Vel.Z = FMath::Max(St.Vel.Z, 0.0);
			// Rolling: keep velocity along the nose, apply rolling friction and brakes
			const double Fl = FMath::Max(FMath::Sqrt(St.Fwd.X * St.Fwd.X + St.Fwd.Y * St.Fwd.Y), 1e-6);
			const double Sp = FMath::Max(0.0, (St.Vel.X * St.Fwd.X + St.Vel.Y * St.Fwd.Y) / Fl);
			const double Ns = FMath::Max(0.0, Sp - Dt * (0.15 + Sp * 0.012 + St.Brake * 4.5));
			St.Vel.X = St.Fwd.X / Fl * Ns;
			St.Vel.Y = St.Fwd.Y / Fl * Ns;
		}
		else if (!bGearOk)
		{
			Crash(EGripenCrashReason::GearUp);
		}
		else if (Pitch >= (AS ? 0.56 : 0.46))
		{
			Crash(EGripenCrashReason::TailStrike);
		}
		else if (St.Vel.Z <= (AS ? -8.0 : -6.0))
		{
			Crash(EGripenCrashReason::HardLanding);
		}
		else
		{
			Crash(EGripenCrashReason::Terrain);
		}
	}
	else
	{
		St.bLanded = false;
	}
}
