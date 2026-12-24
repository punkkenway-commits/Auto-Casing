// Balance data: units, airframes, special weapons and difficulty levels.
#include "SgWorld.h"

namespace sg {

const UnitType& unitType(TypeId t) {
	using C = UnitClass;
	using M = ModelId;
	// name, model, class, hp, score, centre, halfLen, radius, vertical, cruise, top, turn, gunRange, gunDamage, missileRange, missileEvery, flak
	static const UnitType table[] = {
		{"Wick", M::Tern, C::Fighter, 100.0f, 0, {}, 5.0f, 3.2f, false, 235.0f, 520.0f, 1.0f, 1400.0f, 3.0f, 2700.0f, 3.0f, false},
		{"Lantern", M::Tern, C::Fighter, 260.0f, 0, {}, 5.0f, 4.0f, false, 240.0f, 420.0f, 0.62f, 1000.0f, 1.2f, 2100.0f, 10.0f, false},
		{"Roake", M::Magpie, C::Fighter, 420.0f, 0, {}, 5.0f, 4.0f, false, 270.0f, 480.0f, 0.85f, 1100.0f, 1.6f, 2400.0f, 7.0f, false},
		{"Perennial", M::Perennial, C::Airship, 3000.0f, 0, {}, 250.0f, 78.0f, false, 42.0f, 60.0f, 0.03f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Tithe", M::Tithe, C::Fighter, 45.0f, 120, {}, 1.0f, 5.5f, false, 205.0f, 265.0f, 0.46f, 850.0f, 1.0f, 0.0f, 0.0f, false},
		{"Lien", M::Lien, C::Fighter, 95.0f, 220, {}, 3.0f, 6.5f, false, 235.0f, 330.0f, 0.58f, 950.0f, 1.4f, 2100.0f, 9.0f, false},
		{"Excise", M::Excise, C::Fighter, 120.0f, 300, {}, 6.0f, 6.5f, false, 300.0f, 460.0f, 0.42f, 950.0f, 1.6f, 2900.0f, 8.0f, false},
		{"Escrow", M::Escrow, C::Bomber, 330.0f, 500, {}, 10.0f, 9.0f, false, 165.0f, 205.0f, 0.16f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Collector Nine", M::Magpie, C::Fighter, 820.0f, 3000, {}, 5.0f, 6.0f, false, 270.0f, 470.0f, 0.92f, 1050.0f, 2.0f, 2500.0f, 6.0f, false},
		{"Collector", M::Lien, C::Fighter, 180.0f, 600, {}, 4.0f, 6.5f, false, 260.0f, 420.0f, 0.74f, 1000.0f, 1.7f, 2400.0f, 7.5f, false},
		{"Ledger", M::Ledger, C::Fortress, 99999.0f, 0, {}, 100.0f, 30.0f, false, 70.0f, 90.0f, 0.04f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Engine", M::LedgerEngine, C::Structure, 330.0f, 900, {}, 22.0f, 13.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Turret", M::Turret, C::Ground, 120.0f, 250, {0.0f, 0.0f, 2.0f}, 1.0f, 8.0f, false, 0.0f, 0.0f, 0.0f, 2600.0f, 4.0f, 0.0f, 0.0f, true},
		{"Vault core", M::LedgerCore, C::Structure, 1000.0f, 6000, {}, 1.0f, 22.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Flak", M::FlakGun, C::Ground, 60.0f, 110, {0.0f, 0.0f, 3.0f}, 1.0f, 9.0f, false, 0.0f, 0.0f, 0.0f, 2700.0f, 5.0f, 0.0f, 0.0f, true},
		{"Launcher", M::SamTruck, C::Ground, 60.0f, 160, {0.0f, 0.0f, 3.0f}, 4.0f, 8.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 4000.0f, 14.0f, false},
		{"Radar", M::RadarDish, C::Ground, 70.0f, 160, {0.0f, 0.0f, 9.0f}, 1.0f, 12.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Crawler", M::Crawler, C::Ground, 70.0f, 120, {0.0f, 0.0f, 2.5f}, 3.0f, 8.0f, false, 15.0f, 18.0f, 0.4f, 1900.0f, 3.0f, 0.0f, 0.0f, true},
		{"Land-train", M::TrainEngine, C::Ground, 420.0f, 900, {0.0f, 0.0f, 10.0f}, 24.0f, 11.0f, false, 34.0f, 40.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Freight car", M::TrainCar, C::Ground, 200.0f, 250, {0.0f, 0.0f, 10.0f}, 18.0f, 10.0f, false, 34.0f, 40.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Siege gun", M::SiegeCar, C::Ground, 360.0f, 900, {0.0f, 0.0f, 14.0f}, 24.0f, 12.0f, false, 34.0f, 40.0f, 0.1f, 9500.0f, 150.0f, 0.0f, 0.0f, false},
		{"Bailiff", M::Corvette, C::Ship, 300.0f, 700, {0.0f, 0.0f, 8.0f}, 34.0f, 11.0f, false, 11.0f, 14.0f, 0.05f, 2700.0f, 4.5f, 0.0f, 0.0f, true},
		{"Writ", M::Cruiser, C::Ship, 680.0f, 1800, {0.0f, 0.0f, 14.0f}, 78.0f, 18.0f, false, 9.0f, 11.0f, 0.03f, 3000.0f, 5.0f, 4200.0f, 13.0f, true},
		{"Tanker", M::Tanker, C::Ship, 520.0f, 400, {0.0f, 0.0f, 12.0f}, 85.0f, 18.0f, false, 8.0f, 9.0f, 0.03f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Clamp tower", M::ClampTower, C::Structure, 240.0f, 450, {0.0f, 0.0f, 110.0f}, 85.0f, 19.0f, true, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Jammer", M::JammerMast, C::Structure, 170.0f, 450, {0.0f, 0.0f, 58.0f}, 44.0f, 14.0f, true, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Relay", M::RelayTower, C::Structure, 220.0f, 500, {0.0f, 0.0f, 50.0f}, 40.0f, 20.0f, true, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Fuel tank", M::FuelTank, C::Structure, 80.0f, 200, {0.0f, 0.0f, 11.0f}, 1.0f, 20.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Vault", M::VaultTower, C::Structure, 460.0f, 1200, {0.0f, 0.0f, 140.0f}, 115.0f, 32.0f, true, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Governor", M::Governor, C::Structure, 520.0f, 1500, {0.0f, 0.0f, 210.0f}, 165.0f, 40.0f, true, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Searchlight", M::Searchlight, C::Ground, 35.0f, 100, {0.0f, 0.0f, 14.0f}, 1.0f, 11.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},
	};
	static_assert(sizeof(table) / sizeof(table[0]) == static_cast<size_t>(TypeId::Count), "one row per unit type");
	return table[static_cast<size_t>(t)];
}

const AirframeSpec& airframe(int index) {
	// speeds in m/s, rates in rad/s
	static const AirframeSpec table[kAirframeCount] = {
		{"TERN", "Courier turned fighter", "Built to carry seed stock between moorings. It forgives everything and asks for nothing, which is why the Perennial kept it.",
			ModelId::Tern, Special::Volley, 28, 4, 76, 4, 100.0f, 85.0f, 235.0f, 520.0f, 62.0f, 80.0f, 1.15f, 3.6f, 0.26f, 0.0f, 6, 7, 5, 5},
		{"SHRIKE", "Close-in fighter", "Forward-swept wings and a temper. Turns inside anything the Authority owns, as long as you stay close enough to see faces.",
			ModelId::Shrike, Special::Arc, 18, 3, 64, 5, 95.0f, 75.0f, 230.0f, 495.0f, 66.0f, 92.0f, 1.38f, 4.3f, 0.32f, 0.0f, 5, 10, 4, 6},
		{"HERON", "Heavy strike aircraft", "Two engines, two seats, one of them full of bombs. Bring it where the ground needs an argument.",
			ModelId::Heron, Special::Hammer, 30, 1, 88, 4, 145.0f, 95.0f, 225.0f, 535.0f, 54.0f, 68.0f, 0.98f, 2.9f, 0.22f, 0.0f, 7, 4, 9, 10},
		{"NIGHTJAR", "Low-observable hunter", "A wing with no edges for a radar to hold. Enemy locks take longer, and the Lance reaches further than they do.",
			ModelId::Nightjar, Special::Lance, 20, 2, 60, 6, 90.0f, 80.0f, 240.0f, 560.0f, 58.0f, 74.0f, 1.08f, 3.2f, 0.24f, 0.5f, 8, 6, 4, 7},
		{"MAGPIE", "The Collector's own", "Nine was the only pilot trusted with one. It is still warm.",
			ModelId::Magpie, Special::Volley, 42, 6, 84, 6, 115.0f, 80.0f, 250.0f, 600.0f, 78.0f, 90.0f, 1.32f, 4.1f, 0.32f, 0.15f, 9, 9, 6, 8},
	};
	return table[std::max(0, std::min(index, kAirframeCount - 1))];
}

const char* specialName(Special s) {
	switch (s) {
	case Special::Volley: return "VOLLEY";
	case Special::Arc: return "ARC COIL";
	case Special::Hammer: return "HAMMER";
	case Special::Lance: return "LANCE";
	}
	return "";
}

const char* specialHint(Special s) {
	switch (s) {
	case Special::Volley: return "Locks several targets at once and fires one missile at each.";
	case Special::Arc: return "Throws lightning at everything close ahead. No lock needed.";
	case Special::Hammer: return "Glide bomb with a wide blast. Watch the impact ring.";
	case Special::Lance: return "Very long range, very fast, hits hard.";
	}
	return "";
}

const Difficulty& difficulty(int level) {
	static const Difficulty table[3] = {
		{"BREEZE", 0.35f, 0.55f, 0.72f, 0.7f, 1, 1, 1, true},
		{"GALE", 0.68f, 1.0f, 1.0f, 1.0f, 2, 2, 1, false},
		{"STORM", 0.80f, 1.15f, 1.10f, 1.2f, 3, 2, 1, false},
	};
	return table[std::max(0, std::min(level, 2))];
}

} // namespace sg
