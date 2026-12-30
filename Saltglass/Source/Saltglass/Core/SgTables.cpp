// Balance data: units, airframes, special weapons and difficulty levels.
#include "SgWorld.h"

namespace sg {

const UnitType& unitType(TypeId t) {
	using C = UnitClass;
	using M = ModelId;
	// name, model, class, hp, score, centre, halfLen, radius, vertical, cruise, top, turn, gunRange, gunDamage, missileRange, missileEvery, flak
	static const UnitType table[] = {
		{"Wick", M::F16C, C::Fighter, 100.0f, 0, {}, 5.0f, 3.2f, false, 235.0f, 520.0f, 1.0f, 1400.0f, 3.0f, 2700.0f, 3.0f, false},
		{"Lantern", M::F16C, C::Fighter, 260.0f, 0, {}, 5.0f, 4.0f, false, 240.0f, 420.0f, 0.62f, 1000.0f, 1.2f, 2100.0f, 10.0f, false},
		{"Roake", M::Su57, C::Fighter, 420.0f, 0, {}, 5.0f, 4.0f, false, 270.0f, 480.0f, 0.85f, 1100.0f, 1.6f, 2400.0f, 7.0f, false},
		{"Perennial", M::Perennial, C::Airship, 3000.0f, 0, {}, 250.0f, 78.0f, false, 42.0f, 60.0f, 0.03f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"S-70", M::S70, C::Fighter, 45.0f, 120, {}, 3.0f, 5.5f, false, 205.0f, 265.0f, 0.46f, 850.0f, 1.0f, 0.0f, 0.0f, false},
		{"MiG-29", M::MiG29, C::Fighter, 95.0f, 220, {}, 4.0f, 6.5f, false, 235.0f, 330.0f, 0.58f, 950.0f, 1.4f, 2100.0f, 9.0f, false},
		{"MiG-31", M::MiG31, C::Fighter, 120.0f, 300, {}, 7.0f, 6.5f, false, 300.0f, 460.0f, 0.42f, 950.0f, 1.6f, 2900.0f, 8.0f, false},
		{"Tu-95MS", M::Tu95, C::Bomber, 330.0f, 500, {}, 18.0f, 10.0f, false, 165.0f, 205.0f, 0.16f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"Collector Nine", M::Su57, C::Fighter, 820.0f, 3000, {}, 5.0f, 6.0f, false, 270.0f, 470.0f, 0.92f, 1050.0f, 2.0f, 2500.0f, 6.0f, false},
		{"Collector", M::Su35, C::Fighter, 180.0f, 600, {}, 6.0f, 6.5f, false, 260.0f, 420.0f, 0.74f, 1000.0f, 1.7f, 2400.0f, 7.5f, false},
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
		{"MiG-21", M::MiG21, C::Fighter, 70.0f, 160, {}, 4.5f, 6.0f, false, 240.0f, 320.0f, 0.50f, 850.0f, 1.2f, 1700.0f, 11.0f, false},
		{"MiG-23", M::MiG23, C::Fighter, 95.0f, 230, {}, 5.0f, 6.5f, false, 250.0f, 370.0f, 0.48f, 900.0f, 1.4f, 2500.0f, 9.0f, false},
		{"MiG-25", M::MiG25, C::Fighter, 130.0f, 380, {}, 8.0f, 7.0f, false, 310.0f, 470.0f, 0.34f, 0.0f, 0.0f, 3000.0f, 9.0f, false},
		{"Mirage F1", M::MirageF1, C::Fighter, 95.0f, 240, {}, 4.5f, 6.5f, false, 240.0f, 340.0f, 0.60f, 950.0f, 1.4f, 2200.0f, 9.0f, false},
		{"Su-24", M::Su24, C::Bomber, 190.0f, 420, {}, 8.0f, 7.5f, false, 215.0f, 290.0f, 0.30f, 0.0f, 0.0f, 0.0f, 0.0f, false},
		{"F-4", M::F4, C::Fighter, 130.0f, 280, {}, 6.0f, 7.0f, false, 250.0f, 360.0f, 0.44f, 1000.0f, 1.7f, 2400.0f, 9.0f, false},
	};
	static_assert(sizeof(table) / sizeof(table[0]) == static_cast<size_t>(TypeId::Count), "one row per unit type");
	return table[static_cast<size_t>(t)];
}

const AirframeSpec& airframe(int index) {
	// speeds in m/s, rates in rad/s
	static const AirframeSpec table[kAirframeCount] = {
		{"F-16C", "Multirole fighter", "One engine, a bubble of glass and a stick at the pilot's right hand. It forgives everything and asks for little, which is why the Perennial kept it.",
			ModelId::F16C, ModelId::Aim9, ModelId::Aim120, "AIM-9X", "AIM-120C", Special::Volley, 28, 4, 76, 4, 100.0f, 85.0f, 235.0f, 520.0f, 62.0f, 80.0f, 1.15f, 3.6f, 0.26f, 0.0f, 6, 7, 5, 5},
		{"TYPHOON", "Air superiority fighter", "A delta wing with foreplanes, unstable on purpose. Turns inside anything the Authority owns and carries the longest reach on the deck.",
			ModelId::Typhoon, ModelId::Aim9, ModelId::Meteor, "AIM-9L", "METEOR", Special::Lance, 20, 2, 64, 5, 95.0f, 75.0f, 230.0f, 495.0f, 66.0f, 92.0f, 1.38f, 4.3f, 0.32f, 0.0f, 5, 10, 4, 7},
		{"F-15E", "Strike fighter", "Two engines, two seats and a load of guided bombs. Bring it where the ground needs an argument.",
			ModelId::F15E, ModelId::Aim9, ModelId::Gbu31, "AIM-9X", "GBU-31", Special::Hammer, 30, 1, 88, 4, 145.0f, 95.0f, 225.0f, 535.0f, 54.0f, 68.0f, 0.98f, 2.9f, 0.22f, 0.0f, 7, 4, 9, 10},
		{"F-22A", "Stealth fighter", "Every edge is aligned to send radar somewhere else. Enemy locks take longer, and six missiles wait behind closed doors.",
			ModelId::F22A, ModelId::Aim9, ModelId::Aim120, "AIM-9X", "AIM-120D", Special::Volley, 36, 6, 60, 6, 90.0f, 80.0f, 240.0f, 560.0f, 58.0f, 74.0f, 1.12f, 3.4f, 0.26f, 0.5f, 8, 7, 4, 7},
		{"SU-57", "Stealth fighter", "Movable wing roots, fins that turn whole, engines set wide apart. Collector Nine flies the other one.",
			ModelId::Su57, ModelId::R73, ModelId::R77, "R-73", "R-77M", Special::Volley, 42, 6, 84, 6, 115.0f, 80.0f, 250.0f, 600.0f, 78.0f, 90.0f, 1.32f, 4.1f, 0.32f, 0.15f, 9, 9, 6, 8},
		{"SU-35S", "Air superiority fighter", "Nozzles that swivel, and wings that will not let go of the air. The Collectors fly it in pairs. You get one to yourself.",
			ModelId::Su35, ModelId::R73, ModelId::R77, "R-73", "R-77-1", Special::Volley, 36, 6, 88, 6, 125.0f, 78.0f, 245.0f, 575.0f, 74.0f, 92.0f, 1.36f, 4.2f, 0.34f, 0.0f, 8, 10, 7, 7},
		{"MIG-29", "Frontline fighter", "Light, blunt and quick off the mark. The Authority buys them by the dozen, and one more or less was never going to be noticed.",
			ModelId::MiG29, ModelId::R73, ModelId::R77, "R-73", "R-77", Special::Volley, 26, 4, 66, 4, 105.0f, 82.0f, 238.0f, 540.0f, 72.0f, 82.0f, 1.24f, 3.9f, 0.30f, 0.0f, 7, 8, 5, 5},
		{"MIG-31", "Interceptor", "Two seats, two enormous engines and missiles that reach over the horizon. Nothing catches it. It does not care much for corners.",
			ModelId::MiG31, ModelId::R73, ModelId::R33, "R-73", "R-33", Special::Lance, 26, 2, 60, 5, 140.0f, 98.0f, 270.0f, 650.0f, 70.0f, 64.0f, 0.90f, 2.6f, 0.20f, 0.0f, 10, 4, 8, 8},
		{"TU-95MS", "Strategic bomber", "Fifty metres of wing and eight propellers. It turns like a town. Bring patience and cruise missiles.",
			ModelId::Tu95, ModelId::R73, ModelId::Kh101, "R-73", "KH-101", Special::Lance, 44, 4, 72, 10, 420.0f, 84.0f, 185.0f, 262.0f, 34.0f, 46.0f, 0.70f, 1.5f, 0.20f, 0.0f, 2, 1, 10, 10},
		{"S-70", "Stealth drone", "A flying wing without a seat. You steer it from the deck of the Perennial, through a camera in the nose.",
			ModelId::S70, ModelId::R73, ModelId::Kab500, "R-73", "KAB-500S", Special::Hammer, 24, 1, 64, 4, 85.0f, 76.0f, 205.0f, 320.0f, 46.0f, 68.0f, 1.04f, 3.2f, 0.22f, 0.6f, 4, 5, 3, 9},
		{"SU-25", "Ground attack", "Straight wings, a titanium bathtub around the pilot and a pylon for every occasion. Slow, stubborn, and very hard to discourage.",
			ModelId::Su25, ModelId::R60, ModelId::Fab500, "R-60", "FAB-500", Special::Hammer, 38, 1, 72, 8, 200.0f, 68.0f, 185.0f, 290.0f, 42.0f, 86.0f, 1.10f, 3.1f, 0.28f, 0.0f, 3, 6, 10, 10},
		{"B-2A", "Stealth bomber", "One enormous wing and nothing else. Radar sees a bird; the ground sees two open doors, and then not much. Do not ask it to hurry.",
			ModelId::B2, ModelId::Aim9, ModelId::Gbu31, "AIM-9X", "GBU-31", Special::Hammer, 56, 1, 64, 8, 300.0f, 80.0f, 200.0f, 285.0f, 34.0f, 48.0f, 0.74f, 1.6f, 0.20f, 0.75f, 2, 2, 8, 10},
		{"F-14D", "Fleet defence fighter", "Two seats, two engines set far apart, and wings that fold themselves back when you push the throttle. Its missiles were built to reach for bombers.",
			ModelId::F14, ModelId::Aim9, ModelId::Aim54, "AIM-9M", "AIM-54C", Special::Lance, 26, 4, 68, 6, 130.0f, 78.0f, 240.0f, 590.0f, 70.0f, 86.0f, 1.10f, 3.3f, 0.28f, 0.0f, 9, 7, 7, 8},
		{"SU-34", "Fighter bomber", "The crew sits side by side in an armoured cabin behind a nose like a duck's bill. It arrives with everything and leaves with nothing.",
			ModelId::Su34, ModelId::R73, ModelId::Kh31, "R-73", "KH-31", Special::Lance, 34, 2, 72, 6, 180.0f, 86.0f, 232.0f, 510.0f, 56.0f, 72.0f, 1.02f, 3.0f, 0.24f, 0.0f, 7, 5, 9, 10},
		{"MIG-25PD", "Interceptor", "Mostly steel, because anything lighter would soften at its speed. Point it, light it and leave. The missiles are as long as a car.",
			ModelId::MiG25, ModelId::R60, ModelId::R40, "R-60", "R-40", Special::Lance, 24, 2, 56, 4, 150.0f, 102.0f, 280.0f, 690.0f, 74.0f, 58.0f, 0.82f, 2.3f, 0.18f, 0.0f, 10, 3, 9, 8},
		{"MIG-23MLD", "Swing-wing fighter", "One big engine and wings that fold back when it is time to hurry. It lands on roads that would break anything more delicate.",
			ModelId::MiG23, ModelId::R60, ModelId::R24, "R-60", "R-24R", Special::Volley, 24, 2, 62, 4, 105.0f, 80.0f, 238.0f, 560.0f, 76.0f, 82.0f, 1.10f, 3.4f, 0.28f, 0.0f, 8, 6, 5, 5},
		{"MIRAGE F1", "Multirole fighter", "A high wing, half-cones in its intakes and manners that never surprise. Half the pilots on the Seven Roads learned to fight in one.",
			ModelId::MirageF1, ModelId::Magic, ModelId::Super530, "MAGIC II", "SUPER 530F", Special::Lance, 22, 2, 64, 4, 100.0f, 80.0f, 232.0f, 525.0f, 62.0f, 78.0f, 1.14f, 3.6f, 0.28f, 0.0f, 7, 7, 5, 6},
		{"MIG-21BIS", "Light fighter", "A tube with an engine in it and just enough wing. Older than everyone on the deck, and still first off the ground.",
			ModelId::MiG21, ModelId::R60, ModelId::R3, "R-60", "R-13M", Special::Volley, 18, 2, 56, 4, 88.0f, 84.0f, 235.0f, 540.0f, 74.0f, 74.0f, 1.12f, 4.0f, 0.26f, 0.0f, 7, 7, 3, 4},
		{"SU-24M", "Low-level bomber", "Two seats next to each other, wings that sweep, and a radar that reads the ground in the dark. It prefers weather nobody else flies in.",
			ModelId::Su24, ModelId::R60, ModelId::Kab500, "R-60", "KAB-500", Special::Hammer, 34, 1, 60, 6, 165.0f, 88.0f, 235.0f, 525.0f, 56.0f, 66.0f, 0.92f, 2.6f, 0.22f, 0.0f, 7, 3, 8, 10},
		{"MIRAGE 2000C", "Air defence fighter", "A pure delta with a tall fin. It climbs like a lift, and it bleeds speed in a turn, so finish the turn quickly.",
			ModelId::Mirage2000, ModelId::Magic, ModelId::Super530, "MAGIC II", "SUPER 530D", Special::Lance, 22, 2, 68, 4, 95.0f, 82.0f, 236.0f, 550.0f, 72.0f, 86.0f, 1.26f, 4.1f, 0.30f, 0.0f, 8, 8, 4, 6},
		{"RAFALE C", "Omnirole fighter", "Foreplanes tucked against the wing and two small engines that never seem to tire. Good at everything, and it knows it.",
			ModelId::Rafale, ModelId::Mica, ModelId::Meteor, "MICA", "METEOR", Special::Lance, 26, 3, 76, 5, 105.0f, 76.0f, 234.0f, 520.0f, 70.0f, 90.0f, 1.36f, 4.2f, 0.32f, 0.10f, 7, 9, 5, 8},
		{"F/A-18C", "Carrier fighter", "Built to be thrown off a ship and caught by it again. It points its nose wherever you like, fast or slow.",
			ModelId::F18, ModelId::Aim9, ModelId::Aim120, "AIM-9X", "AIM-120C", Special::Volley, 30, 4, 78, 5, 112.0f, 74.0f, 228.0f, 500.0f, 64.0f, 90.0f, 1.28f, 3.7f, 0.32f, 0.0f, 6, 8, 6, 7},
		{"F-35A", "Stealth fighter", "No glass in front of you: everything is painted inside the helmet. Two bays, one engine, and a radar picture that belongs to everyone.",
			ModelId::F35, ModelId::Aim9, ModelId::Aim120, "AIM-9X", "AIM-120D", Special::Volley, 28, 4, 58, 5, 95.0f, 80.0f, 232.0f, 505.0f, 60.0f, 76.0f, 1.08f, 3.2f, 0.26f, 0.45f, 6, 6, 5, 8},
		{"A-10C", "Ground attack", "A gun with an aircraft around it. Straight wings, engines out of reach, and a pilot who has stopped worrying about paint.",
			ModelId::A10, ModelId::Aim9, ModelId::Agm65, "AIM-9M", "AGM-65", Special::Hammer, 40, 1, 74, 8, 215.0f, 64.0f, 175.0f, 270.0f, 38.0f, 84.0f, 1.12f, 2.9f, 0.28f, 0.0f, 2, 6, 10, 10},
		{"F-4E", "Strike fighter", "Two seats, two smoking engines and wings bent as if someone had stood on them. It wins arguments by weight.",
			ModelId::F4, ModelId::Aim9, ModelId::Aim7, "AIM-9L", "AIM-7M", Special::Volley, 28, 2, 72, 5, 135.0f, 88.0f, 235.0f, 560.0f, 66.0f, 70.0f, 0.98f, 3.0f, 0.22f, 0.0f, 8, 4, 8, 7},
		{"JAS 39C", "Light multirole fighter", "Small, quick to turn round, and happy on eight hundred metres of road. Six people and a truck keep it flying.",
			ModelId::Gripen, ModelId::Aim9, ModelId::Meteor, "AIM-9L", "METEOR", Special::Lance, 20, 2, 66, 4, 90.0f, 72.0f, 228.0f, 505.0f, 64.0f, 90.0f, 1.32f, 4.1f, 0.32f, 0.0f, 6, 9, 3, 6},
	};
	return table[std::max(0, std::min(index, kAirframeCount - 1))];
}

const char* specialHint(Special s) {
	switch (s) {
	case Special::Volley: return "Locks several targets at once and fires one missile at each.";
	case Special::Hammer: return "Heavy bomb with a wide blast. Watch the impact ring.";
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
