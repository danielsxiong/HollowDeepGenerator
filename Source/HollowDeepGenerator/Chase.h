#pragma once
#include "Mansion.h"

namespace Mansion
{
struct Hunter
{
	Point Position;
	Point Direction;
	bool Alert = false;
};

// Each rectangle has a short list of open edges. All pursuers share one
// search rooted at the player's current rectangle.
class Chase
{
	struct Link { int To; Point Door; };
	List<Link, 8> Links[256];
	int Parent[256]{};
	Point Doors[256]{};
	int Target = -1;

	int Locate(const Plan& Floor, Point P) const;
	void Search(int Goal);
	Point Waypoint(const Plan& Floor, Point P, Point Goal) const;
public:
	List<Hunter, 36> Hunters;
	void Reset(const Plan& Floor);
	void Tick(const Plan& Floor, Point Player, double Seconds);
};
}
