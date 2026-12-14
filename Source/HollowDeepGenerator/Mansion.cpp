// Copyright Hollow Deep. All Rights Reserved.
#include "Mansion.h"

namespace Mansion
{
static_assert(sizeof(int) == 4);
template<class T> static T Min(T A, T B) { if (A < B) { return A; } return B; }
template<class T> static T Max(T A, T B) { if (A > B) { return A; } return B; }
template<class T> static T Abs(T A) { if (A < 0) { return -A; } return A; }
template<class T> static void Swap(T& A, T& B) { T Temp = A; A = B; B = Temp; }
static float Lerp(float A, float B, float Alpha) { return A + (B - A) * Alpha; }

struct CellPosition
{
	int X, Y;
	bool operator==(CellPosition P) const { return X == P.X && Y == P.Y; }
	CellPosition operator+(CellPosition P) const { return {X + P.X, Y + P.Y}; }
	CellPosition operator*(int N) const { return {X * N, Y * N}; }
};

static int MansionSeed(int Seed, int Stream)
{
	unsigned Value = static_cast<unsigned>(Seed) + static_cast<unsigned>(Stream) * 0x9E3779B9u;
	Value ^= Value >> 16;
	Value *= 0x7FEB352Du;
	Value ^= Value >> 15;
	Value *= 0x846CA68Bu;
	Value ^= Value >> 16;
	return static_cast<int>(Value);
}

// Keep the seeded System.Random sequence used by HollowDeepUnity. Both the
// subtractive state and the order of draws matter, including Next(1).
class PlanRandom
{
	int State[56] = {};
	int A = 0;
	int B = 21;

	static int Difference(int Left, int Right)
	{
		int Result = static_cast<int>(static_cast<unsigned>(Left) - static_cast<unsigned>(Right));
		if (Result < 0) { Result += 2147483647; }
		return Result;
	}

public:
	explicit PlanRandom(int Seed)
	{
		if (Seed == (-2147483647 - 1)) { Seed = 2147483647; }
		int Previous = 161803398 - Abs(Seed);
		State[55] = Previous;
		int Current = 1;
		for (int I = 1; I < 55; ++I)
		{
			const int Slot = (21 * I) % 55;
			State[Slot] = Current;
			Current = Difference(Previous, Current);
			Previous = State[Slot];
		}
		for (int Pass = 0; Pass < 4; ++Pass)
		{
			for (int I = 1; I <= 55; ++I)
			{
				State[I] = Difference(State[I], State[1 + (I + 30) % 55]);
			}
		}
	}

	double Sample()
	{
		A = 1 + A % 55;
		B = 1 + B % 55;
		State[A] = Difference(State[A], State[B]);
		if (State[A] == 2147483647) { --State[A]; }
		return State[A] * (1.0 / 2147483647);
	}

	int Next(int Count) { return static_cast<int>(Sample() * Count); }
	float Range(float Low, float High) { return Low + (High - Low) * static_cast<float>(Sample()); }
};

struct FSite
{
	CellPosition Cell;
	List<int, 4> Neighbors;
	bool bHall = false;
};

struct FEdge
{
	int From;
	int To;
};

// Coordinates stay in the plan's right/up axes.
struct FGraph
{
	const CellPosition Directions[4] = {{1,0}, {0,1}, {-1,0}, {0,-1}};
	List<FSite, 36> Sites;
	int Cells[6][6]{}; // Zero means vacant. Store each site index plus one.
	List<List<int, 60>, 60> Passages;
	List<FEdge, 144> SharedDoors;
	int Width = 0;
	int Height = 0;
	int Entry = -1;
	int Exit = -1;
	int Side = -1;
	CellPosition Outward = {};

	bool Inside(CellPosition P) const
	{
		return P.X >= 0 && P.X < Width && P.Y >= 0 && P.Y < Height;
	}

	int Find(CellPosition P) const
	{
		if (!Inside(P)) { return -1; }
		return Cells[P.X][P.Y] - 1;
	}

	int Add(CellPosition P)
	{
		const int Index = Sites.Add({P, {}, false});
		Cells[P.X][P.Y] = Index + 1;
		return Index;
	}

	void Link(int A, int B)
	{
		Sites[A].Neighbors.Add(B);
		Sites[B].Neighbors.Add(A);
	}

	bool OnBorder(CellPosition A, CellPosition B) const
	{
		return (A.X == B.X && (A.X == 0 || A.X == Width - 1)) ||
			(A.Y == B.Y && (A.Y == 0 || A.Y == Height - 1));
	}

	List<CellPosition, 4> Openings(int Index) const
	{
		List<CellPosition, 4> Result;
		for (CellPosition D : Directions)
		{
			const CellPosition P = Sites[Index].Cell + D;
			const int Other = Find(P);
			if (Inside(P) && (Other < 0 || !Sites[Index].Neighbors.Contains(Other)))
			{
				Result.Add(D);
			}
		}
		return Result;
	}

	bool IsBend(int I) const { return Sites[I].bHall && Sites[I].Neighbors.Num() == 2; }

	// Collapse degree-two hall nodes into one route. A pair of neighboring
	// chambers can instead share a partition with an offset opening.
	void MakeRoutes(PlanRandom& Random)
	{
		bool Used[36][36]{};
		List<int, 60> Candidates;
		for (int I = 0; I < Sites.Num(); ++I)
		{
			if (IsBend(I)) { continue; }
			for (int J : Sites[I].Neighbors)
			{
				if (Used[I][J]) { continue; }
				List<int, 60>& Route = Passages.Append();
				Route.Add(I);
				int Prev = I;
				for (;;)
				{
					Used[Prev][J] = Used[J][Prev] = true;
					Route.Add(J);
					if (!IsBend(J)) { break; }
					int Next = Sites[J].Neighbors[0];
					if (Next == Prev) { Next = Sites[J].Neighbors[1]; }
					Prev = J;
					J = Next;
				}
				if (Route.Num() == 2 && !Sites[I].bHall && !Sites[J].bHall)
				{
					Candidates.Add(Passages.Num() - 1);
				}
			}
		}
		const int Target = 2 + Random.Next(3);
		bool Paired[36]{};
		while (!Candidates.IsEmpty() && SharedDoors.Num() < Target)
		{
			const int Pick = Random.Next(Candidates.Num());
			List<int, 60>& Pair = Passages[Candidates[Pick]];
			Candidates.RemoveAt(Pick);
			if (Paired[Pair[0]] || Paired[Pair[1]]) { continue; }
			SharedDoors.Add({Pair[0], Pair[1]});
			Paired[Pair[0]] = true;
			Paired[Pair[1]] = true;
			Pair.SetNum(0);
		}
		for (int I = Passages.Num() - 1; I >= 0; --I)
		{
			if (Passages[I].IsEmpty()) { Passages.RemoveAt(I); }
		}
	}

	bool Build(PlanRandom& Random, int LoopCount)
	{
		Width = 4 + Random.Next(2);
		Height = 4 + Random.Next(2);
		if (Width == 4 && Height == 4) { Height = 5; }
		if ((Width - 1) * (Height - 1) < LoopCount + 10)
		{
			if (Random.Next(2) == 0) { ++Width; }
			else { ++Height; }
		}

		// Start with a circuit with a dogleg. Reserve its two bends so later
		// branches cannot turn the whole circuit into a perimeter hallway.
		const bool bTranspose = Random.Next(2) == 0;
		const bool bFlipX = Random.Next(2) == 0;
		const bool bFlipY = Random.Next(2) == 0;
		int Across = Width;
		int Deep = Height;
		if (bTranspose) { Swap(Across, Deep); }
		const int Reach = 2 + Random.Next(Min(3, Across - 1) - 1);
		const int Rise = 2 + Random.Next(Min(3, Deep - 2) - 1);
		const int OriginX = Random.Next(Across - Reach);
		const int OriginY = 1 + Random.Next(Deep - Rise - 1);
		const int Turn = 1 + Random.Next(Reach - 1);
		auto Append = [&](int X, int Y)
		{
			X += OriginX;
			Y += OriginY;
			if (bFlipX) { X = Across - 1 - X; }
			if (bFlipY) { Y = Deep - 1 - Y; }
			if (bTranspose) { Swap(X, Y); }
			const int I = Add({X, Y});
			if (I > 0) { Link(I - 1, I); }
		};
		for (int X = 0; X <= Turn; ++X) { Append(X, 0); }
		for (int X = Turn; X <= Reach; ++X) { Append(X, 1); }
		for (int Y = 2; Y <= Rise; ++Y) { Append(Reach, Y); }
		for (int X = Reach - 1; X >= 0; --X) { Append(X, Rise); }
		for (int Y = Rise - 1; Y > 0; --Y) { Append(0, Y); }
		const int Circuit = Sites.Num();
		Link(Circuit - 1, 0);
		Sites[Turn].bHall = Sites[Turn + 1].bHall = true;

		int Count = Width * Height;
		CellPosition Vacant{-1, -1};
		if (Random.Next(2) == 0)
		{
			const CellPosition All[] = {{0,0}, {Width-1,0}, {0,Height-1}, {Width-1,Height-1}};
			List<CellPosition, 4> Corners;
			for (CellPosition P : All) { if (Find(P) < 0) { Corners.Add(P); } }
			if (Corners.IsEmpty()) { return false; }
			Vacant = Corners[Random.Next(Corners.Num())];
			--Count;
		}
		while (Sites.Num() < Count)
		{
			struct FBranch { int Parent; CellPosition Cell; };
			List<FBranch, 144> Options, Extensions;
			for (int I = 0; I < Sites.Num(); ++I)
			{
				if (I == Turn || I == Turn + 1) { continue; }
				for (CellPosition D : Directions)
				{
					const CellPosition P = Sites[I].Cell + D;
					if (!Inside(P) || P == Vacant || Find(P) >= 0) { continue; }
					Options.Add({I, P});
					if (Sites[I].Neighbors.Num() == 1) { Extensions.Add({I, P}); }
				}
			}
			if (Options.IsEmpty()) { return false; }
			if (!Extensions.IsEmpty() && Random.Next(4) != 0) { Options = Extensions; }
			const FBranch Choice = Options[Random.Next(Options.Num())];
			Side = Add(Choice.Cell);
			Link(Choice.Parent, Side);
		}

		List<int, 60> Junctions;
		for (int I = 0; I < Sites.Num(); ++I)
		{
			if (Sites[I].Neighbors.Num() >= 3) { Junctions.Add(I); }
		}
		if (Junctions.IsEmpty()) { return false; }
		Sites[Junctions[Random.Next(Junctions.Num())]].bHall = true;
		List<FEdge, 144> Endpoints;
		for (int I = 0; I < Circuit; ++I)
		{
			if (Sites[I].bHall || Openings(I).IsEmpty()) { continue; }
			for (int D = 2; D < Circuit - 1; ++D)
			{
				const int J = (I + D) % Circuit;
				if (!Sites[J].bHall && Min(D, Circuit - D) <= 4) { Endpoints.Add({J, I}); }
			}
		}
		if (Endpoints.IsEmpty()) { return false; }
		const FEdge Pair = Endpoints[Random.Next(Endpoints.Num())];
		Entry = Pair.From;
		Exit = Pair.To;
		const List<CellPosition, 4> FreeSides = Openings(Exit);
		Outward = FreeSides[Random.Next(FreeSides.Num())];

		int BorderGaps = 2 * (Width + Height) - 4;
		List<FEdge, 144> Extra;
		for (int I = 0; I < Sites.Num(); ++I)
		{
			for (CellPosition D : Directions)
			{
				if (D.X < 0 || D.Y < 0) { continue; }
				const int J = Find(Sites[I].Cell + D);
				if (J < 0) { continue; }
				if (Sites[I].Neighbors.Contains(J))
				{
					if (OnBorder(Sites[I].Cell, Sites[J].Cell)) { --BorderGaps; }
					continue;
				}
				if (I == Side || J == Side || I == Turn || I == Turn + 1 || J == Turn || J == Turn + 1 ||
					(I == Entry && J == Exit) || (I == Exit && J == Entry) ||
					(I == Exit && D == Outward) || (J == Exit && D * -1 == Outward)) { continue; }
				Extra.Add({I, J});
			}
		}
		for (int Loops = 1; Loops < LoopCount;)
		{
			if (Extra.IsEmpty()) { return false; }
			const int Pick = Random.Next(Extra.Num());
			const FEdge Edge = Extra[Pick];
			Extra.RemoveAt(Pick);
			if (OnBorder(Sites[Edge.From].Cell, Sites[Edge.To].Cell))
			{
				if (BorderGaps == 1) { continue; }
				--BorderGaps;
			}
			Link(Edge.From, Edge.To);
			++Loops;
		}
		List<int, 60> HallSites;
		for (int I = 0; I < Sites.Num(); ++I)
		{
			if (!Sites[I].bHall && I != Entry && I != Exit && Sites[I].Neighbors.Num() >= 2) { HallSites.Add(I); }
		}
		const int MoreHalls = Min(HallSites.Num(), 3 + Random.Next(3));
		for (int H = 0; H < MoreHalls; ++H)
		{
			List<int, 60> Spaced;
			for (int I : HallSites)
			{
				bool bAdjacent = false;
				for (CellPosition D : Directions)
				{
					const int Other = Find(Sites[I].Cell + D);
					if (Other >= 0 && Sites[Other].bHall) { bAdjacent = true; break; }
				}
				if (!bAdjacent) { Spaced.Add(I); }
			}
			if (Spaced.IsEmpty()) { Spaced = HallSites; }
			const int Hall = Spaced[Random.Next(Spaced.Num())];
			for (int I = 0; I < HallSites.Num(); ++I)
			{
				if (HallSites[I] == Hall) { HallSites.RemoveAt(I); break; }
			}
			Sites[Hall].bHall = true;
		}
		MakeRoutes(Random);
		return true;
	}
};

struct FBand
{
	float Center;
	float Width;
};

static List<FBand, 6> Bands(PlanRandom& Random, int Count)
{
	List<FBand, 6> Result;
	float Edge = 0;
	for (int I = 0; I < Count; ++I)
	{
		const float Width = Random.Range(22, 29);
		Result.Add({Edge + Width * 0.5f, Width});
		Edge += Width;
	}
	for (FBand& Band : Result) { Band.Center -= Edge * 0.5f; }
	return Result;
}

constexpr float HallWidth = 3.75f;
static float HallPosition(PlanRandom& Random, const List<FBand, 6>& Axis, int Index)
{
	const FBand& Band = Axis[Index];
	if (Index == 0 && Random.Next(4) == 0) { return Band.Center - (Band.Width - HallWidth) * 0.5f; }
	if (Index == Axis.Num() - 1 && Random.Next(4) == 0) { return Band.Center + (Band.Width - HallWidth) * 0.5f; }
	return Band.Center + Random.Range(-0.19f, 0.19f) * Band.Width;
}

static float Inset(PlanRandom& Random, bool bOutside)
{
	if (!bOutside) { return Random.Range(2.95f, 5.45f); }
	if (Random.Next(4) == 0) { return 0; }
	return Random.Range(0.8f, 5.8f);
}

static float DoorPosition(PlanRandom& Random, float Low, float High, float Width)
{
	const float Margin = Width * 0.5f + 0.55f;
	if (High - Low <= 2 * Margin) { return (Low + High) * 0.5f; }
	return Random.Range(Low + Margin, High - Margin);
}

struct FRect
{
	float Left, Bottom, Right, Top;
	void Transpose()
	{
		Swap(Left, Bottom);
		Swap(Right, Top);
	}
};

struct GeometryBuilder
{
	PlanRandom& Random;
	const FGraph& Graph;
	Plan& Layout;
	double Mirror;
	List<FBand, 6> Columns, Rows;
	List<FRect, 36> Bounds;

	Point World(float X, float Y) const { return {X * Mirror, Y}; }

	void Region(FRect Rect, int RoomIndex = -1)
	{
		Mansion::Region& Area = Layout.Regions.Append();
		Area.Min = World(Rect.Left, Rect.Bottom);
		Area.Max = World(Rect.Right, Rect.Top);
		if (Mirror < 0) { Swap(Area.Min.X, Area.Max.X); }
		Area.RoomIndex = RoomIndex;
	}

	void Join(int A, int B, List<FRect, 36>& Rooms)
	{
		const bool bDepth = Graph.Sites[A].Cell.X == Graph.Sites[B].Cell.X;
		FRect First = Rooms[A], Second = Rooms[B];
		if (bDepth) { First.Transpose(); Second.Transpose(); }
		if (First.Left > Second.Left) { Swap(First, Second); Swap(A, B); }
		const float Edge = Lerp(First.Right, Second.Left, Random.Range(0.32f, 0.68f));
		First.Right = Second.Left = Edge;
		const float From = Max(First.Bottom, Second.Bottom);
		const float To = Min(First.Top, Second.Top);
		const float Width = Random.Range(2.7f, 3.65f);
		const float Door = DoorPosition(Random, From, To, Width);
		auto OnWall = [&](float Value)
		{
			if (bDepth) { return World(Value, Edge); }
			return World(Edge, Value);
		};
		Layout.Walls.Add({OnWall(From), OnWall(Door - Width * 0.5f), true});
		Layout.Walls.Add({OnWall(Door + Width * 0.5f), OnWall(To), true});
		if (bDepth) { First.Transpose(); Second.Transpose(); }
		Rooms[A] = First;
		Rooms[B] = Second;
	}

	void Corridor(int A, int B)
	{
		FRect First = Bounds[A], Last = Bounds[B];
		const CellPosition P = Graph.Sites[A].Cell, Q = Graph.Sites[B].Cell;
		const bool bDepth = P.X == Q.X;
		FBand Band = Columns[Min(P.X, Q.X)];
		if (bDepth)
		{
			Band = Rows[Min(P.Y, Q.Y)];
			First.Transpose();
			Last.Transpose();
		}
		const bool bReverse = First.Left > Last.Left;
		if (bReverse) { Swap(First, Last); }
		float NearDoor = DoorPosition(Random, First.Bottom, First.Top, HallWidth);
		float FarDoor = DoorPosition(Random, Last.Bottom, Last.Top, HallWidth);
		const float Low = Max(First.Bottom, Last.Bottom);
		const float High = Min(First.Top, Last.Top);
		if (High - Low >= HallWidth && Random.Next(3) == 0)
		{
			NearDoor = FarDoor = DoorPosition(Random, Low, High, HallWidth);
		}
		const float Half = HallWidth * 0.5f;
		const float Middle = Band.Center + Band.Width * 0.5f + Random.Range(-0.45f, 0.45f);
		FRect Bend{Middle - Half, Min(NearDoor, FarDoor) - Half, Middle + Half, Max(NearDoor, FarDoor) + Half};
		FRect Start{First.Right, NearDoor - Half, Bend.Left, NearDoor + Half};
		FRect End{Bend.Right, FarDoor - Half, Last.Left, FarDoor + Half};
		if (bDepth) { Start.Transpose(); Bend.Transpose(); End.Transpose(); }
		if (bReverse) { Swap(Start, End); }
		Region(Start);
		Region(Bend);
		Region(End);
	}

	void Build()
	{
		Columns = Bands(Random, Graph.Width);
		Rows = Bands(Random, Graph.Height);
		List<int, 60> Order;
		Order.Add(Graph.Entry);
		Bounds.SetNum(Graph.Sites.Num());
		for (int I = 0; I < Graph.Sites.Num(); ++I)
		{
			if (I != Graph.Entry) { Order.Add(I); }
		}
		for (int I : Order)
		{
			const FSite& Site = Graph.Sites[I];
			const int X = Site.Cell.X, Y = Site.Cell.Y;
			if (Site.bHall)
			{
				const float CX = HallPosition(Random, Columns, X);
				const float CY = HallPosition(Random, Rows, Y);
				const float R = HallWidth * 0.5f;
				// Unity stores a float origin and size. Reconstructing the far
				// edge the same way matters for the exact-width door test.
				const float Left = CX - R, Bottom = CY - R;
				Bounds[I] = {Left, Bottom, Left + HallWidth, Bottom + HallWidth};
			}
			else
			{
				const FBand& C = Columns[X];
				const FBand& R = Rows[Y];
				Bounds[I] = {
					C.Center - C.Width/2 + Inset(Random, X == 0),
					R.Center - R.Width/2 + Inset(Random, Y == 0),
					C.Center + C.Width/2 - Inset(Random, X == Graph.Width - 1),
					R.Center + R.Width/2 - Inset(Random, Y == Graph.Height - 1)};
				FRect& Rect = Bounds[I];
				Rect.Right = Rect.Left + (Rect.Right - Rect.Left);
				Rect.Top = Rect.Bottom + (Rect.Top - Rect.Bottom);
			}
		}
		// Door pairs expand to touch. Other corridors still use the original
		// insets, so a new partition never moves an unrelated corridor.
		List<FRect, 36> Rooms = Bounds;
		for (FEdge Edge : Graph.SharedDoors) { Join(Edge.From, Edge.To, Rooms); }
		const FRect& Entry = Rooms[Graph.Entry];
		Layout.Entrance = World((Entry.Left + Entry.Right) / 2, Entry.Bottom + 2);
		for (int I : Order)
		{
			if (Graph.IsBend(I)) { continue; }
			if (Graph.Sites[I].bHall) { Region(Rooms[I]); continue; }
			const int RoomIndex = Layout.RoomCount++;
			if (I == Graph.Exit) { Layout.ExitRoom = RoomIndex; }
			if (I == Graph.Side) { Layout.SideRoom = RoomIndex; }
			Region(Rooms[I], RoomIndex);
		}
		for (const List<int, 60>& Route : Graph.Passages)
		{
			for (int J = 1; J < Route.Num(); ++J)
			{
				Corridor(Route[J-1], Route[J]);
				if (J + 1 < Route.Num()) { Region(Bounds[Route[J]]); }
			}
		}
		Random.Next(Graph.Passages.Num()); // Unity selects its passage patrol before the stairs.
		FRect Exit = Bounds[Graph.Exit];
		const CellPosition Out = Graph.Outward;
		if (Out.Y != 0) { Exit.Transpose(); }
		float Side = Exit.Right;
		if (Out.X < 0 || Out.Y < 0) { Side = Exit.Left - 3.6f; }
		const float Door = DoorPosition(Random, Exit.Bottom, Exit.Top, 2.9f);
		FRect Steps{Side, Door - 1.45f, Side + 3.6f, Door + 1.45f};
		if (Out.Y != 0) { Steps.Transpose(); }
		Layout.StairDirection = {Out.X * Mirror, static_cast<double>(Out.Y)};
		Layout.StairRegion = Layout.Regions.Num();
		Region(Steps);
	}
};

// Subtract all neighboring intervals from each edge. This keeps the full
// opening at a bend or a T intersection and leaves shared partitions intact.
static void Outline(Plan& Layout)
{
	for (const Mansion::Region& Area : Layout.Regions)
	{
		for (int Axis = 0; Axis < 2; ++Axis)
		{
			const int Along = 1 - Axis;
			for (int Direction = 0; Direction < 2; ++Direction)
			{
				const bool bPositive = Direction == 1;
				double Edge = Area.Min[Axis];
				if (bPositive) { Edge = Area.Max[Axis]; }
				List<Point, 256> Openings;
				for (const Mansion::Region& Other : Layout.Regions)
				{
					double Opposite = Other.Max[Axis];
					if (bPositive) { Opposite = Other.Min[Axis]; }
					if (Abs(Edge - Opposite) > 0.001) { continue; }
					const double Low = Max(Area.Min[Along], Other.Min[Along]);
					const double High = Min(Area.Max[Along], Other.Max[Along]);
					if (High > Low + 0.001) { Openings.Add({Low, High}); }
				}
				for (int I = 1; I < Openings.Num(); ++I)
				{
					for (int J = I; J > 0 && Openings[J].X < Openings[J-1].X; --J)
					{
						Swap(Openings[J], Openings[J-1]);
					}
				}
				double Cursor = Area.Min[Along];
				auto WallTo = [&](double End)
				{
					if (End <= Cursor + 0.001) { return; }
					Wall& Segment = Layout.Walls.Append();
					Segment.Start[Axis] = Segment.End[Axis] = Edge;
					Segment.Start[Along] = Cursor;
					Segment.End[Along] = End;
					// Keep a consistent winding around the perimeter.
					if (bPositive == (Axis == 1)) { Swap(Segment.Start, Segment.End); }
				};
				for (Point Opening : Openings)
				{
					WallTo(Opening.X);
					Cursor = Max(Cursor, Opening.Y);
				}
				WallTo(Area.Max[Along]);
			}
		}
	}
}

bool Generate(int RunSeed, int FloorIndex, Plan& OutLayout)
{
	OutLayout.Regions.SetNum(0);
	OutLayout.Walls.SetNum(0);
	OutLayout.RoomCount = 0;
	if (FloorIndex < 0 || FloorIndex >= 7) { return false; }
	PlanRandom Variation(MansionSeed(RunSeed, 4));
	int Loops = 2 + Variation.Next(4);
	for (int I = 0; I < FloorIndex; ++I)
	{
		int Next = 2 + Variation.Next(3);
		if (Next >= Loops) { ++Next; }
		Loops = Next;
	}
	int FloorSeed = RunSeed;
	if (FloorIndex > 0) { FloorSeed = MansionSeed(RunSeed, FloorIndex + 16); }
	int LayoutSeed = MansionSeed(FloorSeed, 3);
	for (int Attempt = 0; Attempt < 8; ++Attempt)
	{
		PlanRandom Random(LayoutSeed);
		double Mirror = 1;
		if (Random.Next(2) == 0) { Mirror = -1; }
		FGraph Graph;
		if (!Graph.Build(Random, Loops))
		{
			LayoutSeed = MansionSeed(LayoutSeed, 3);
			continue;
		}
		OutLayout.LoopCount = Loops;
		GeometryBuilder Geometry{Random, Graph, OutLayout, Mirror, {}, {}, {}};
		Geometry.Build();
		Outline(OutLayout);
		return true;
	}
	return false;
}
}
