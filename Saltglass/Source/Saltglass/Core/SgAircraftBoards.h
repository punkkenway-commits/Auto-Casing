// Instrument panels of the newer types, each laid out like that of the real aircraft. A part of SgAircraft.cpp,
// which includes it once, inside its unnamed namespace, before furnish(); it is not a header of its own.

void furnishMore(const Board& p, Office who, bool rear, float h) {
	using namespace show;
	auto shield = [&](float hw, uint32_t color) { for (const float y : {-1.0f, 1.0f}) p.lamps(y * hw - 0.022f, y * hw + 0.022f, -0.008f, 3, color, 0.7f, 0.006f); };
	switch (who) {
	case Office::MiG21: {
		// The hooded tube of the radar high in the middle, small round dials packed around it, the white line below.
		p.strip(0.0f, 0.135f, 0.0f, 0.50f, 0.0065f, p.white);
		shield(0.235f, 0xFF4020);
		p.block(0.0f, 0.040f, 0.066f, 0.062f, 0.0f, 0.040f, p.black, 0.006f);
		p.dial(0.0f, 0.040f, 0.050f, Scope, true, 0.040f);
		p.dial(0.0f, 0.172f, 0.050f, Director, true);
		p.dial(0.0f, 0.290f, 0.050f, Compass, true);
		p.dial(-0.112f, 0.050f, 0.036f, Airspeed, true);
		p.dial(-0.112f, 0.142f, 0.036f, Altimeter, true);
		p.dial(-0.112f, 0.232f, 0.034f, Climb, true);
		p.dial(-0.112f, 0.318f, 0.032f, Clock, true);
		p.dial(-0.195f, 0.085f, 0.034f, Load, true);
		p.dial(-0.195f, 0.172f, 0.034f, Airspeed, true);
		p.dial(0.112f, 0.050f, 0.036f, Rpm, true);
		p.dial(0.112f, 0.142f, 0.034f, Heat, true);
		p.dial(0.112f, 0.232f, 0.034f, Pressure, true);
		p.dial(0.112f, 0.318f, 0.030f, Pressure, true);
		p.dial(0.195f, 0.085f, 0.032f, Pressure, true);
		p.dial(0.195f, 0.172f, 0.032f, Pressure, true);
		p.block(0.200f, 0.262f, 0.040f, 0.040f, 0.0f, 0.014f, p.plate, 0.004f); // the older radar warner: a lamp for each quarter, no picture
		for (const float z : {0.246f, 0.278f}) p.lamps(0.184f, 0.216f, z, 2, 0xFFB040, 0.45f, 0.014f);
		p.block(-0.200f, 0.272f, 0.050f, 0.050f, 0.0f, 0.012f, p.plate, 0.003f);
		p.knob(-0.220f, 0.262f, 0.011f, 0.012f);
		p.knob(-0.180f, 0.262f, 0.011f, 0.012f);
		p.lamps(-0.235f, -0.165f, 0.298f, 4, 0x40E070, 0.5f, 0.012f);
		p.gearHandle(-h + 0.040f, 0.090f);
		p.lamps(-0.27f, -0.06f, 0.375f, 8, 0xFFB040, 0.5f);
		p.lamps(0.06f, 0.27f, 0.375f, 8, 0xFF4020, 0.4f);
		p.toggles(-0.29f, -0.05f, 0.415f, 9);
		p.toggles(0.05f, 0.29f, 0.415f, 9);
		break;
	}
	case Office::MiG23: {
		// No radar tube: its picture is thrown on the glass above. A lever and a gauge for the sweep of the wings on the left.
		p.strip(0.0f, 0.0f, 0.0f, 0.50f, 0.0065f, p.white);
		shield(0.24f, 0xFF4020);
		p.dial(0.0f, 0.075f, 0.056f, Director, true);
		p.dial(0.0f, 0.208f, 0.056f, Compass, true);
		p.dial(-0.115f, 0.052f, 0.040f, Airspeed, true);
		p.dial(-0.115f, 0.150f, 0.040f, Altimeter, true);
		p.dial(-0.115f, 0.246f, 0.036f, Climb, true);
		p.dial(-0.205f, 0.065f, 0.034f, Load, true);
		p.dial(-0.205f, 0.152f, 0.034f, Pressure, true); // sweep of the wings
		p.screen(-0.222f, 0.252f, 0.046f, 0.046f, WarnerEast, false);
		p.dial(0.115f, 0.052f, 0.038f, Rpm, true);
		p.dial(0.115f, 0.148f, 0.036f, Heat, true);
		p.dial(0.115f, 0.240f, 0.034f, Pressure, true);
		p.dial(0.203f, 0.052f, 0.032f, Pressure, true);
		p.dial(0.203f, 0.136f, 0.032f, Pressure, true);
		p.dial(0.203f, 0.218f, 0.030f, Clock, true);
		p.block(0.215f, 0.298f, 0.075f, 0.040f, 0.0f, 0.010f, p.plate, 0.003f); // the board of warning lamps
		for (int i = 0; i < 3; ++i) p.lamps(0.155f, 0.275f, 0.276f + 0.022f * static_cast<float>(i), 5, i == 0 ? 0xFF4020 : 0xFFB040, 0.45f, 0.010f);
		p.block(0.0f, 0.330f, 0.075f, 0.042f, 0.0f, 0.014f, p.plate, 0.004f);
		p.lamps(-0.055f, 0.055f, 0.312f, 5, 0x40E070, 0.6f, 0.014f);
		p.toggles(-0.055f, 0.055f, 0.342f, 5, 0.014f);
		p.gearHandle(-h + 0.045f, 0.110f);
		p.lamps(-0.30f, -0.10f, 0.325f, 7, 0xFFB040, 0.5f);
		p.toggles(-0.31f, -0.05f, 0.395f, 9);
		p.toggles(0.05f, 0.31f, 0.395f, 9);
		break;
	}
	case Office::MiG25: {
		// The radar under a rubber hood at the top on the right; two of everything for two engines; a big gauge of Mach.
		p.strip(0.0f, 0.0f, 0.0f, 0.50f, 0.0065f, p.white);
		shield(0.27f, 0xFF4020);
		p.block(0.140f, 0.058f, 0.072f, 0.072f, 0.0f, 0.040f, p.black, 0.008f);
		p.screen(0.140f, 0.058f, 0.050f, 0.050f, Scope, false, 0.040f);
		p.dial(0.0f, 0.100f, 0.055f, Director, true);
		p.dial(0.0f, 0.232f, 0.055f, Compass, true);
		p.dial(-0.122f, 0.065f, 0.050f, Airspeed, true);
		p.dial(-0.122f, 0.180f, 0.046f, Altimeter, true);
		p.dial(-0.122f, 0.282f, 0.036f, Climb, true);
		p.dial(-0.228f, 0.060f, 0.036f, Load, true);
		p.dial(-0.228f, 0.152f, 0.036f, Pressure, true);
		p.dial(-0.228f, 0.242f, 0.034f, Clock, true);
		p.dial(0.102f, 0.196f, 0.034f, Rpm, true);
		p.dial(0.180f, 0.196f, 0.034f, Rpm, true);
		p.dial(0.102f, 0.278f, 0.034f, Heat, true);
		p.dial(0.180f, 0.278f, 0.034f, Heat, true);
		p.dial(0.247f, 0.150f, 0.026f, Pressure, true);
		p.dial(0.247f, 0.214f, 0.026f, Pressure, true);
		p.block(0.247f, 0.282f, 0.028f, 0.032f, 0.0f, 0.014f, p.plate, 0.004f); // the radar warner: a lamp for each quarter
		for (const float z : {0.270f, 0.294f}) p.lamps(0.236f, 0.258f, z, 2, 0xFFB040, 0.45f, 0.014f);
		p.gearHandle(-h + 0.050f, 0.090f);
		p.lamps(-0.31f, -0.05f, 0.355f, 10, 0xFFB040, 0.5f);
		p.lamps(0.05f, 0.31f, 0.355f, 10, 0x40E070, 0.4f);
		p.toggles(-0.31f, -0.05f, 0.405f, 9);
		p.toggles(0.05f, 0.31f, 0.405f, 9);
		break;
	}
	case Office::Su24: {
		if (rear) { // the navigator, on the right: a big hooded tube for radar and television, a chart, few flight instruments
			shield(0.25f, 0xFF4020);
			p.block(0.0f, 0.118f, 0.118f, 0.114f, 0.0f, 0.060f, p.black, 0.010f);
			p.screen(0.0f, 0.112f, 0.090f, 0.086f, Scope, false, 0.060f);
			for (int i = 0; i < 5; ++i) p.knob(-0.080f + 0.040f * static_cast<float>(i), 0.217f, 0.008f, 0.060f);
			p.dial(-0.175f, 0.062f, 0.038f, Airspeed, true);
			p.dial(-0.175f, 0.156f, 0.038f, Altimeter, true);
			p.dial(-0.265f, 0.100f, 0.034f, Clock, true);
			p.dial(0.175f, 0.062f, 0.038f, Compass, true);
			p.dial(0.175f, 0.156f, 0.036f, Director, true);
			p.screen(0.266f, 0.110f, 0.040f, 0.044f, WarnerEast, false);
			p.block(-0.180f, 0.276f, 0.100f, 0.046f, 0.0f, 0.012f, p.plate, 0.004f);
			p.keypad(-0.180f, 0.276f, 7, 3, 0.025f, 0.024f, 0.012f);
			p.block(0.180f, 0.276f, 0.100f, 0.046f, 0.0f, 0.012f, p.plate, 0.004f); // the weapons
			p.lamps(0.105f, 0.255f, 0.254f, 7, 0x40E070, 0.6f, 0.012f);
			p.toggles(0.105f, 0.255f, 0.288f, 7, 0.012f);
			p.lamps(-0.30f, 0.30f, 0.345f, 16, 0xFFB040, 0.4f);
			p.toggles(-0.30f, 0.30f, 0.385f, 16);
			break;
		}
		// The pilot, on the left: flight instruments, and a tube that shows the ground ahead when flying low.
		shield(0.25f, 0xFF4020);
		p.dial(-0.058f, 0.085f, 0.053f, Director, true);
		p.dial(-0.058f, 0.215f, 0.053f, Compass, true);
		p.dial(-0.168f, 0.055f, 0.041f, Airspeed, true);
		p.dial(-0.168f, 0.155f, 0.041f, Altimeter, true);
		p.dial(-0.168f, 0.252f, 0.036f, Climb, true);
		p.dial(-0.265f, 0.080f, 0.034f, Load, true);
		p.dial(-0.265f, 0.168f, 0.034f, Clock, true);
		p.block(0.105f, 0.095f, 0.094f, 0.090f, 0.0f, 0.034f, p.black, 0.008f);
		p.screen(0.105f, 0.095f, 0.070f, 0.066f, Repeater, false, 0.034f);
		p.dial(0.062f, 0.242f, 0.036f, Pressure, true);
		p.dial(0.148f, 0.242f, 0.036f, Pressure, true);
		p.dial(0.255f, 0.060f, 0.034f, Pressure, true);
		p.dial(0.255f, 0.145f, 0.034f, Rpm, true);
		p.dial(0.255f, 0.230f, 0.034f, Heat, true);
		p.lamps(-0.30f, 0.30f, 0.315f, 16, 0xFFB040, 0.45f);
		p.lamps(-0.30f, 0.30f, 0.340f, 16, 0x40E070, 0.35f);
		p.toggles(-0.30f, 0.30f, 0.385f, 16);
		break;
	}
	case Office::MirageF1: {
		// The ball in the middle; the radar tube stands out under a hood at the top on the right, above the engine's dials.
		shield(0.24f, 0xFF4020);
		p.block(0.170f, 0.066f, 0.072f, 0.078f, 0.0f, 0.040f, p.black, 0.008f);
		p.screen(0.170f, 0.060f, 0.052f, 0.054f, Scope, false, 0.040f);
		for (int i = 0; i < 3; ++i) p.knob(0.130f + 0.040f * static_cast<float>(i), 0.134f, 0.008f, 0.040f);
		p.dial(0.0f, 0.088f, 0.060f, Ball);
		p.dial(0.0f, 0.228f, 0.058f, Compass);
		p.dial(-0.120f, 0.060f, 0.040f, Airspeed);
		p.dial(-0.120f, 0.160f, 0.040f, Altimeter);
		p.dial(-0.120f, 0.256f, 0.036f, Climb);
		p.dial(-0.205f, 0.088f, 0.032f, Load);
		p.dial(-0.205f, 0.168f, 0.032f, Clock);
		p.dial(-0.205f, 0.248f, 0.032f, Warner);
		p.dial(0.118f, 0.204f, 0.035f, Rpm);
		p.dial(0.205f, 0.204f, 0.035f, Heat);
		p.dial(0.118f, 0.286f, 0.032f, Pressure);
		p.screen(0.212f, 0.292f, 0.044f, 0.032f, Captions, false);
		p.gearHandle(-h + 0.042f, 0.085f);
		p.lamps(-0.24f, -0.16f, 0.302f, 4, 0x40E070, 0.6f);
		p.toggles(-0.28f, -0.09f, 0.345f, 7);
		p.toggles(0.09f, 0.28f, 0.345f, 7);
		p.keypad(-0.180f, 0.395f, 6, 2, 0.024f, 0.022f, 0.004f);
		p.keypad(0.180f, 0.395f, 6, 2, 0.024f, 0.022f, 0.004f);
		break;
	}
	case Office::Mirage2000: {
		// One tube only, for the radar, right below the glass. Flight dials on the left above the board that chooses
		// the weapons; the right half belongs to the engine, the systems and the radar warner.
		p.block(0.0f, 0.005f, 0.090f, 0.026f, 0.0f, 0.030f, p.plate, 0.005f);
		p.keypad(0.0f, 0.005f, 7, 2, 0.022f, 0.018f, 0.030f);
		shield(0.23f, 0xFF4020);
		p.screen(0.0f, 0.112f, 0.066f, 0.066f, Radar, true);
		p.dial(0.0f, 0.250f, 0.050f, Ball);
		p.dial(0.0f, 0.362f, 0.048f, Compass);
		p.dial(-0.134f, 0.068f, 0.038f, Airspeed);
		p.dial(-0.222f, 0.068f, 0.036f, Altimeter);
		p.dial(-0.134f, 0.158f, 0.036f, Climb);
		p.dial(-0.222f, 0.154f, 0.034f, Load);
		p.block(-0.170f, 0.272f, 0.092f, 0.058f, 0.0f, 0.012f, p.plate, 0.004f);
		p.glass(-0.170f, 0.236f, 0.070f, 0.011f, 0.0132f, Readout);
		p.lamps(-0.236f, -0.104f, 0.262f, 6, 0x40E070, 0.6f, 0.012f);
		p.keypad(-0.170f, 0.296f, 6, 2, 0.026f, 0.022f, 0.012f);
		p.dial(0.134f, 0.068f, 0.038f, Rpm);
		p.dial(0.222f, 0.068f, 0.036f, Heat);
		p.dial(0.134f, 0.158f, 0.034f, Pressure);
		p.dial(0.222f, 0.154f, 0.034f, Warner);
		p.dial(0.122f, 0.250f, 0.032f, Pressure);
		p.dial(0.122f, 0.330f, 0.030f, Clock);
		p.screen(0.216f, 0.268f, 0.046f, 0.050f, Captions, false);
		p.gearHandle(-h + 0.040f, 0.070f);
		p.toggles(-0.28f, -0.08f, 0.395f, 8);
		p.toggles(0.08f, 0.28f, 0.395f, 8);
		break;
	}
	case Office::Rafale: {
		// One picture level with the head, focused far away; two panes at the sides that are worked by touch.
		p.block(0.0f, 0.000f, 0.120f, 0.022f, 0.0f, 0.040f, p.plate, 0.006f);
		p.keypad(0.0f, 0.000f, 9, 2, 0.024f, 0.017f, 0.040f);
		p.block(0.0f, 0.125f, 0.118f, 0.098f, 0.0f, 0.030f, p.black, 0.010f);
		p.screen(0.0f, 0.125f, 0.100f, 0.080f, Panorama, false, 0.030f);
		p.screen(-0.222f, 0.175f, 0.074f, 0.090f, Radar, false);
		p.screen(0.222f, 0.175f, 0.074f, 0.090f, Stores, false);
		p.screen(-0.060f, 0.292f, 0.036f, 0.036f, Ball, false);
		p.screen(0.060f, 0.292f, 0.036f, 0.036f, Captions, false);
		p.block(0.0f, 0.385f, 0.095f, 0.038f, 0.0f, 0.010f, p.plate, 0.004f);
		p.toggles(-0.07f, 0.07f, 0.375f, 5, 0.010f);
		p.lamps(-0.07f, 0.07f, 0.402f, 6, 0x40E070, 0.4f, 0.010f);
		p.gearHandle(-h + 0.055f, 0.330f);
		p.keypad(-0.200f, 0.345f, 4, 3, 0.024f, 0.022f, 0.004f);
		p.keypad(0.220f, 0.345f, 5, 3, 0.024f, 0.022f, 0.004f);
		shield(0.265f, 0xFF4020);
		break;
	}
	case Office::F18: {
		// Two square displays at the top, a colour map low in the middle, and between them the up-front control
		// with five little windows that name its keys.
		shield(0.29f, 0xFF4020);
		p.block(0.0f, 0.070f, 0.082f, 0.088f, 0.0f, 0.036f, p.plate, 0.006f);
		p.glass(0.0f, 0.004f, 0.062f, 0.012f, 0.0372f, Readout);
		p.keypad(-0.018f, 0.066f, 3, 4, 0.026f, 0.022f, 0.036f);
		for (int i = 0; i < 5; ++i) p.glass(0.054f, 0.030f + 0.021f * static_cast<float>(i), 0.017f, 0.0075f, 0.0372f, Lines);
		p.keypad(0.0f, 0.142f, 6, 1, 0.022f, 0.014f, 0.036f, true);
		p.screen(-0.182f, 0.105f, 0.066f, 0.066f, Stores, true);
		p.screen(0.182f, 0.105f, 0.066f, 0.066f, Radar, true);
		p.screen(0.0f, 0.262f, 0.066f, 0.066f, Compass, true);
		p.screen(-0.168f, 0.262f, 0.062f, 0.046f, Engines, false);
		p.keypad(-0.240f, 0.262f, 1, 4, 0.02f, 0.022f, 0.004f);
		p.dial(0.122f, 0.248f, 0.028f, Ball);
		p.dial(0.192f, 0.248f, 0.028f, Warner);
		p.dial(0.122f, 0.322f, 0.028f, Airspeed);
		p.dial(0.192f, 0.322f, 0.028f, Altimeter);
		p.dial(0.260f, 0.322f, 0.026f, Climb);
		p.lamps(-0.30f, -0.12f, 0.350f, 6, 0xFFB040, 0.5f);
		p.toggles(-0.30f, -0.10f, 0.392f, 8);
		p.toggles(0.10f, 0.30f, 0.392f, 8);
		p.gearHandle(-h + 0.045f, 0.100f);
		p.knob(0.292f, 0.088f, 0.012f, 0.004f);
		break;
	}
	case Office::F35: {
		// A single pane half a metre wide. A few switches, a small spare horizon below it, and nothing else.
		p.block(0.0f, 0.128f, 0.312f, 0.142f, 0.0f, 0.016f, p.black, 0.012f);
		p.screen(-0.146f, 0.128f, 0.144f, 0.120f, Panorama, false, 0.016f);
		p.screen(0.146f, 0.128f, 0.144f, 0.120f, Stores, false, 0.016f);
		p.screen(0.0f, 0.325f, 0.046f, 0.040f, Ball, false);
		p.gearHandle(-0.245f, 0.320f);
		p.toggles(-0.190f, -0.080f, 0.320f, 4);
		p.block(0.170f, 0.322f, 0.080f, 0.036f, 0.0f, 0.010f, p.plate, 0.004f);
		p.toggles(0.110f, 0.230f, 0.312f, 5, 0.010f);
		p.lamps(0.110f, 0.230f, 0.340f, 5, 0x40E070, 0.35f, 0.010f);
		break;
	}
	case Office::A10: {
		// A colour display on each side, real dials between them, and two columns of engine gauges on the right.
		shield(0.28f, 0xFF4020);
		p.block(0.0f, 0.006f, 0.084f, 0.034f, 0.0f, 0.040f, p.plate, 0.005f);
		p.keypad(0.0f, 0.006f, 7, 3, 0.022f, 0.016f, 0.040f);
		p.screen(-0.222f, 0.150f, 0.064f, 0.064f, Compass, true);
		p.screen(0.188f, 0.150f, 0.064f, 0.064f, Stores, true);
		p.dial(-0.016f, 0.128f, 0.045f, Ball);
		p.dial(-0.016f, 0.244f, 0.045f, Compass);
		p.dial(-0.102f, 0.086f, 0.029f, Warner);
		p.dial(-0.102f, 0.160f, 0.029f, Airspeed);
		p.dial(-0.102f, 0.234f, 0.029f, Load);
		p.dial(0.068f, 0.086f, 0.028f, Climb);
		p.dial(0.068f, 0.160f, 0.028f, Altimeter);
		p.dial(0.068f, 0.234f, 0.028f, Clock);
		for (int i = 0; i < 4; ++i) for (int q = 0; q < 2; ++q) p.dial(h - 0.082f + 0.050f * static_cast<float>(q), 0.062f + 0.056f * static_cast<float>(i), 0.0225f, i == 0 ? Heat : (i == 1 ? Rpm : (i == 2 ? Pressure : Rpm)));
		p.block(-0.222f, 0.304f, 0.078f, 0.050f, 0.0f, 0.012f, p.plate, 0.004f); // arms the weapons and the sight, beside the lever of the wheels
		p.toggles(-0.276f, -0.168f, 0.284f, 5, 0.012f);
		p.toggles(-0.276f, -0.168f, 0.322f, 5, 0.012f);
		p.lamps(-0.276f, -0.168f, 0.344f, 4, 0x40E070, 0.4f, 0.012f);
		p.screen(0.195f, 0.300f, 0.066f, 0.046f, Captions, false);
		p.gearHandle(-h + 0.040f, 0.215f);
		p.toggles(-0.30f, -0.06f, 0.400f, 10);
		p.toggles(0.06f, 0.30f, 0.400f, 10);
		p.knob(-0.030f, 0.340f, 0.013f, 0.004f);
		p.knob(0.030f, 0.340f, 0.013f, 0.004f);
		break;
	}
	case Office::F4: {
		if (rear) { // the systems officer: a big scope that pulls out, few flight instruments
			p.block(0.0f, 0.105f, 0.092f, 0.092f, 0.0f, 0.060f, p.black, 0.010f);
			p.dial(0.0f, 0.105f, 0.074f, Scope, false, 0.060f);
			p.dial(-0.155f, 0.060f, 0.034f, Airspeed);
			p.dial(-0.155f, 0.145f, 0.034f, Altimeter);
			p.dial(0.155f, 0.060f, 0.034f, Compass);
			p.dial(0.155f, 0.145f, 0.034f, Clock);
			p.dial(-0.242f, 0.100f, 0.032f, Warner);
			p.dial(0.242f, 0.100f, 0.030f, Ball);
			p.keypad(0.0f, 0.265f, 7, 3, 0.026f, 0.024f, 0.004f);
			p.toggles(-0.30f, -0.12f, 0.270f, 6);
			p.toggles(0.12f, 0.30f, 0.270f, 6);
			p.lamps(-0.28f, 0.28f, 0.350f, 12, 0xFFB040, 0.4f);
			p.toggles(-0.28f, 0.28f, 0.400f, 14);
			break;
		}
		shield(0.28f, 0xFF4020);
		p.block(0.0f, 0.052f, 0.072f, 0.066f, 0.0f, 0.040f, p.black, 0.008f);
		p.dial(0.0f, 0.052f, 0.054f, Scope, false, 0.040f);
		p.dial(0.0f, 0.186f, 0.058f, Ball);
		p.dial(0.0f, 0.316f, 0.055f, Compass);
		p.dial(-0.122f, 0.070f, 0.040f, Airspeed);
		p.dial(-0.122f, 0.170f, 0.038f, Climb);
		p.dial(-0.122f, 0.262f, 0.036f, Load);
		p.dial(0.122f, 0.070f, 0.040f, Altimeter);
		p.dial(0.122f, 0.170f, 0.036f, Clock);
		p.dial(0.122f, 0.260f, 0.034f, Pressure);
		p.dial(-0.210f, 0.070f, 0.032f, Warner);
		p.block(-0.215f, 0.180f, 0.052f, 0.062f, 0.0f, 0.012f, p.plate, 0.004f); // chooses the missiles
		p.lamps(-0.250f, -0.180f, 0.142f, 4, 0x40E070, 0.6f, 0.012f);
		p.toggles(-0.250f, -0.180f, 0.172f, 4, 0.012f);
		p.knob(-0.215f, 0.212f, 0.014f, 0.012f);
		for (int i = 0; i < 4; ++i) for (int q = 0; q < 2; ++q) p.dial(0.212f + 0.066f * static_cast<float>(q), 0.052f + 0.066f * static_cast<float>(i), 0.029f, i == 0 ? Pressure : (i == 1 ? Rpm : (i == 2 ? Heat : Pressure)));
		p.gearHandle(-h + 0.045f, 0.130f);
		p.screen(0.225f, 0.330f, 0.056f, 0.032f, Captions, false);
		p.toggles(-0.30f, -0.09f, 0.345f, 8);
		p.lamps(-0.30f, -0.09f, 0.385f, 7, 0xFFB040, 0.4f);
		p.toggles(0.09f, 0.30f, 0.405f, 8);
		break;
	}
	case Office::Gripen: {
		// Three upright displays of the same size, side by side; no needle anywhere, not even a spare one.
		p.block(0.0f, 0.002f, 0.092f, 0.030f, 0.0f, 0.036f, p.plate, 0.005f);
		p.glass(0.0f, -0.010f, 0.070f, 0.011f, 0.0372f, Readout);
		p.keypad(0.0f, 0.014f, 8, 1, 0.022f, 0.016f, 0.036f);
		shield(0.245f, 0xFF4020);
		p.screen(-0.196f, 0.160f, 0.080f, 0.106f, Flight, true);
		p.screen(0.0f, 0.176f, 0.080f, 0.106f, Panorama, true);
		p.screen(0.196f, 0.160f, 0.080f, 0.106f, Radar, true);
		p.gearHandle(-h + 0.060f, 0.320f);
		p.screen(0.205f, 0.335f, 0.060f, 0.036f, Captions, false);
		p.toggles(-0.215f, -0.110f, 0.335f, 5);
		p.toggles(-0.20f, 0.20f, 0.420f, 12);
		break;
	}
	default: break;
	}
}
