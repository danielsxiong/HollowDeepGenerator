#include "Chase.h"

#if !defined(__wasm__)
#include <cmath>
#endif

namespace Mansion
{
namespace
{
	double Lower(double A, double B) { if (A < B) { return A; } return B; }
	double Higher(double A, double B) { if (A > B) { return A; } return B; }
	double Clamp(double V, double A, double B) { return Higher(A, Lower(B, V)); }
	bool Close(double A, double B) { return A-B < 0.001 && B-A < 0.001; }
	Point Midpoint(const Region& R) { return {(R.Min.X+R.Max.X)/2, (R.Min.Y+R.Max.Y)/2}; }
	double DistSq(Point A, Point B)
	{
		const double X = A.X-B.X, Y = A.Y-B.Y;
		return X*X + Y*Y;
	}
	double Length(Point A, Point B)
	{
#if defined(__wasm__)
		return __builtin_sqrt(DistSq(A, B));
#else
		return std::sqrt(DistSq(A, B));
#endif
	}

	// Swept square with a small clearance around the capsule. Reject
	// shortcuts that would clip the jamb at a doorway or corridor bend.
	bool Clear(const Plan& Floor, Point A, Point B)
	{
		for (const Wall& W : Floor.Walls)
		{
			double NearTime = 0, FarTime = 1;
			for (int Axis = 0; Axis < 2; ++Axis)
			{
				const double Min = Lower(W.Start[Axis], W.End[Axis]) - 0.51;
				const double Max = Higher(W.Start[Axis], W.End[Axis]) + 0.51;
				const double Delta = B[Axis] - A[Axis];
				if (Delta == 0)
				{
					if (A[Axis] < Min || A[Axis] > Max) { FarTime = -1; break; }
					continue;
				}
				const double S = (Min-A[Axis])/Delta, T = (Max-A[Axis])/Delta;
				NearTime = Higher(NearTime, Lower(S,T));
				FarTime = Lower(FarTime, Higher(S,T));
				if (NearTime > FarTime) { break; }
			}
			if (NearTime <= FarTime) { return false; }
		}
		return true;
	}

	Point Approach(const Region& R, Point Door)
	{
		for (int Axis = 0; Axis < 2; ++Axis)
		{
			const double Pad = Lower(0.8, (R.Max[Axis]-R.Min[Axis])/2);
			Door[Axis] = Clamp(Door[Axis], R.Min[Axis]+Pad, R.Max[Axis]-Pad);
		}
		return Door;
	}
}

void Chase::Reset(const Plan& Floor)
{
	Target = -1;
	Hunters.SetNum(0);
	for (auto& Row : Links) { Row.SetNum(0); }
	for (int I = 0; I < Floor.Regions.Num(); ++I)
	{
		const Region& R = Floor.Regions[I];
		if (R.RoomIndex >= 0)
		{
			Point Spawn = Midpoint(R);
			if (R.RoomIndex == 0)
			{
				Spawn.X += 4.5;
				Spawn.Y = Floor.Entrance.Y + 5.5;
			}
			Hunters.Add({Spawn, {0,-1}, false});
		}
		for (int J = 0; J < I; ++J)
		{
			const Region& Q = Floor.Regions[J];
			for (int Axis = 0; Axis < 2; ++Axis)
			{
				const int Along = 1 - Axis;
				if (!Close(R.Min[Axis],Q.Max[Axis]) && !Close(R.Max[Axis],Q.Min[Axis])) { continue; }
				double Low = Higher(R.Min[Along],Q.Min[Along]);
				double High = Lower(R.Max[Along],Q.Max[Along]);
				if (High-Low < 1.1) { continue; }
				const double Edge = Higher(R.Min[Axis], Q.Min[Axis]);
				for (const Wall& W : Floor.Walls)
				{
					if (!W.Shared || !Close(W.Start[Axis],Edge) || !Close(W.End[Axis],Edge)) { continue; }
					const double Left = Lower(W.Start[Along], W.End[Along]);
					const double Right = Higher(W.Start[Along], W.End[Along]);
					if (Close(Left,Low)) { Low = Right; }
					if (Close(Right,High)) { High = Left; }
				}
				if (High-Low < 1.1) { continue; }
				Point Door;
				Door[Axis] = Edge;
				Door[Along] = (Low+High)/2;
				Links[I].Add({J,Door});
				Links[J].Add({I,Door});
			}
		}
	}
}

int Chase::Locate(const Plan& Floor, Point P) const
{
	for (int I = 0; I < Floor.Regions.Num(); ++I)
	{
		const auto& R = Floor.Regions[I];
		if (P.X >= R.Min.X && P.X <= R.Max.X && P.Y >= R.Min.Y && P.Y <= R.Max.Y) { return I; }
	}
	return -1;
}

void Chase::Search(int Goal)
{
	Target = Goal;
	for (int& Value : Parent) { Value = -1; }
	if (Target < 0) { return; }
	List<int,256> Queue;
	Queue.Add(Target);
	Parent[Target] = Target;
	for (int I = 0; I < Queue.Num(); ++I)
	{
		const int From = Queue[I];
		for (const Link& Edge : Links[From])
		{
			if (Parent[Edge.To] >= 0) { continue; }
			Parent[Edge.To] = From;
			Doors[Edge.To] = Edge.Door;
			Queue.Add(Edge.To);
		}
	}
}

Point Chase::Waypoint(const Plan& Floor, Point P, Point Goal) const
{
	if (Clear(Floor,P,Goal)) { return Goal; }
	int I = Locate(Floor,P);
	if (I < 0 || Parent[I] < 0) { return P; }
	if (I == Target)
	{
		// The player can stand slightly closer to a wall than a pursuer.
		const Point Inset = Approach(Floor.Regions[I],Goal);
		if (Clear(Floor,P,Inset)) { return Inset; }
		return P;
	}
	Point Best = P;
	for (int N = 0; N < 4 && I != Target; ++N)
	{
		const int Next = Parent[I];
		const Point Points[] = {Approach(Floor.Regions[I], Doors[I]), Doors[I],
			Approach(Floor.Regions[Next], Doors[I])};
		for (Point Q : Points)
		{
			if (!Clear(Floor,P,Q)) { return Best; }
			Best = Q;
		}
		I = Next;
	}
	return Best;
}

void Chase::Tick(const Plan& Floor, Point Player, double Seconds)
{
	const int Goal = Locate(Floor, Player);
	if (Goal != Target) { Search(Goal); }
	if (Target < 0 || Seconds <= 0) { return; }
	for (Hunter& H : Hunters)
	{
		const double Distance = DistSq(H.Position, Player);
		if (Distance > 32*32) { H.Alert = false; }
		if (!H.Alert && Distance < 16*16 && Clear(Floor,H.Position,Player)) { H.Alert = true; }
		if (!H.Alert || Distance < 1.05*1.05) { continue; }
		const Point Q = Waypoint(Floor,H.Position,Player);
		const double D = Length(H.Position,Q);
		if (D < 0.0001) { continue; }
		H.Direction = {(Q.X-H.Position.X)/D, (Q.Y-H.Position.Y)/D};
		const double Step = Lower(D, 3.4*Lower(Seconds,0.05));
		const Point Candidate{H.Position.X+H.Direction.X*Step,H.Position.Y+H.Direction.Y*Step};
		bool Occupied = false;
		for (const Hunter& Other : Hunters)
		{
			if (&Other != &H && DistSq(Candidate,Other.Position) < 0.85*0.85 &&
				DistSq(Candidate,Other.Position) < DistSq(H.Position,Other.Position))
			{
				Occupied = true;
				break;
			}
		}
		if (!Occupied) { H.Position = Candidate; }
	}
}
}
