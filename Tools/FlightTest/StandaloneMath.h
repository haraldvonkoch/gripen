// Minimal stand-ins for FVector and FMath so the flight model compiles without Unreal.
// Only used by Tools/FlightTest; the game build uses CoreMinimal.h.
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
typedef uint8_t uint8;
struct FVector {
	double X = 0, Y = 0, Z = 0;
	FVector() {}
	FVector(double x, double y, double z) : X(x), Y(y), Z(z) {}
	static const FVector ZeroVector;
	FVector operator+(const FVector& o) const { return {X + o.X, Y + o.Y, Z + o.Z}; }
	FVector operator-(const FVector& o) const { return {X - o.X, Y - o.Y, Z - o.Z}; }
	FVector operator*(double s) const { return {X * s, Y * s, Z * s}; }
	FVector operator/(double s) const { return {X / s, Y / s, Z / s}; }
	FVector& operator+=(const FVector& o) { X += o.X; Y += o.Y; Z += o.Z; return *this; }
	FVector& operator-=(const FVector& o) { X -= o.X; Y -= o.Y; Z -= o.Z; return *this; }
	double Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	double SizeSquared() const { return X * X + Y * Y + Z * Z; }
	FVector GetSafeNormal() const { double s = Size(); return s < 1e-8 ? FVector() : *this / s; }
	static double DotProduct(const FVector& a, const FVector& b) { return a.X * b.X + a.Y * b.Y + a.Z * b.Z; }
	static FVector CrossProduct(const FVector& a, const FVector& b) { return {a.Y * b.Z - a.Z * b.Y, a.Z * b.X - a.X * b.Z, a.X * b.Y - a.Y * b.X}; }
};
inline const FVector FVector::ZeroVector = FVector();
struct FMath {
	template <class T> static T Max(T a, T b) { return std::max(a, b); }
	template <class T> static T Min(T a, T b) { return std::min(a, b); }
	static double Abs(double v) { return std::fabs(v); }
	static double Exp(double v) { return std::exp(v); }
	static double Pow(double a, double b) { return std::pow(a, b); }
	static double Atan2(double y, double x) { return std::atan2(y, x); }
	static double Asin(double v) { return std::asin(v); }
	static double Sqrt(double v) { return std::sqrt(v); }
};
