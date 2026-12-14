#include "Mansion.h"
#include "Chase.h"

// This module runs without a C runtime. Clang lowers fixed-array copies
// and initialization to these two operations.
extern "C" void* memset(void* Target, int Value, unsigned Count)
{
	auto* Bytes = static_cast<unsigned char*>(Target);
	for (unsigned I = 0; I < Count; ++I) { Bytes[I] = static_cast<unsigned char>(Value); }
	return Target;
}

extern "C" void* memcpy(void* Target, const void* Source, unsigned Count)
{
	auto* Bytes = static_cast<unsigned char*>(Target);
	auto* Input = static_cast<const unsigned char*>(Source);
	for (unsigned I = 0; I < Count; ++I) { Bytes[I] = Input[I]; }
	return Target;
}

static Mansion::Plan Floor;
static Mansion::Chase Pursuit;
static float Positions[1 + 36 * 5];

extern "C" float* chase(double X, double Y, double Seconds)
{
	Pursuit.Tick(Floor, {X,Y}, Seconds);
	float* Out = Positions;
	*Out++ = Pursuit.Hunters.Num();
	for (const auto& H : Pursuit.Hunters)
	{
		*Out++ = H.Position.X;
		*Out++ = H.Position.Y;
		*Out++ = H.Direction.X;
		*Out++ = H.Direction.Y;
		*Out++ = H.Alert;
	}
	return Positions;
}
static float Buffer[8 + 5 * (256 + 1280)];

// Snapshot consumed by layout.js. The caller copies it before the next call.
extern "C" float* generate(int Seed, int Index)
{
	if (!Mansion::Generate(Seed, Index, Floor)) { return nullptr; }
	Pursuit.Reset(Floor);
	float* Out = Buffer;
	*Out++ = Floor.RoomCount;
	*Out++ = Floor.LoopCount;
	*Out++ = Floor.Entrance.X;
	*Out++ = Floor.Entrance.Y;
	*Out++ = Floor.StairRegion;
	*Out++ = Floor.ExitRoom;
	*Out++ = Floor.Regions.Num();
	*Out++ = Floor.Walls.Num();
	for (const auto& Area : Floor.Regions)
	{
		*Out++ = Area.Min.X;
		*Out++ = Area.Min.Y;
		*Out++ = Area.Max.X;
		*Out++ = Area.Max.Y;
		*Out++ = Area.RoomIndex;
	}
	for (const auto& Segment : Floor.Walls)
	{
		*Out++ = Segment.Start.X;
		*Out++ = Segment.Start.Y;
		*Out++ = Segment.End.X;
		*Out++ = Segment.End.Y;
		*Out++ = Segment.Shared;
	}
	return Buffer;
}
