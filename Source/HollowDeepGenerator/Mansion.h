// Copyright Hollow Deep. All Rights Reserved.
#pragma once

namespace Mansion
{
// The graph occupies at most 6 x 6 sites with 60 undirected edges.
// Fixed storage lets the same generator run without a heap in WebAssembly.
template<class T, int Capacity>
struct List
{
	T Values[Capacity]{};
	int Count = 0;

	int Num() const { return Count; }
	bool IsEmpty() const { return Count == 0; }
	T& operator[](int Index) { return Values[Index]; }
	const T& operator[](int Index) const { return Values[Index]; }
	T* begin() { return Values; }
	T* end() { return Values + Count; }
	const T* begin() const { return Values; }
	const T* end() const { return Values + Count; }

	void SetNum(int Size)
	{
		if (Size < 0 || Size > Capacity)
		{
#if defined(_MSC_VER)
			__fastfail(8);
#else
			__builtin_trap();
#endif
		}
		Count = Size;
	}

	int Add(const T& Value)
	{
		SetNum(Count + 1);
		Values[Count - 1] = Value;
		return Count - 1;
	}

	T& Append() { return Values[Add(T{})]; }
	bool Contains(const T& Value) const
	{
		for (const T& Item : *this) { if (Item == Value) { return true; } }
		return false;
	}

	void RemoveAt(int Index)
	{
		for (int I = Index + 1; I < Count; ++I) { Values[I - 1] = Values[I]; }
		--Count;
	}
};

struct Point
{
	double X = 0;
	double Y = 0;
	double& operator[](int Axis)
	{
		if (Axis == 0) { return X; }
		return Y;
	}
	double operator[](int Axis) const
	{
		if (Axis == 0) { return X; }
		return Y;
	}
};

struct Region
{
	Point Min, Max;
	int RoomIndex = -1;
};

struct Wall
{
	Point Start, End;
	bool Shared = false;
};

// Metres. Positive X is right, positive Y is up on the plan.
struct Plan
{
	List<Region, 256> Regions;
	List<Wall, 1280> Walls;
	Point Entrance;
	Point StairDirection;
	int StairRegion = -1;
	int ExitRoom = -1;
	int SideRoom = -1;
	int RoomCount = 0;
	int LoopCount = 0;
};

bool Generate(int Seed, int FloorIndex, Plan& Output);
}
