#include "SgStory.h"

namespace sg {

const SpeakerInfo& speaker(Speaker s) {
	static const SpeakerInfo table[] = {
		{"", "", 0xFFFFFF},
		{"ALMANAC", "Tamsin Oduya, weather reader", 0x7FD1C7},
		{"SAMAR", "Samar Idris, Lantern One", 0xF2B04A},
		{"TINDER", "Bram Tilleke, Lantern Two", 0xF08A5D},
		{"CAPTAIN", "Ysolde Quennell, liner Perennial", 0xEDE3CF},
		{"COLLECTOR NINE", "Ansel Roake", 0xC9D3E6},
		{"THE COMPTROLLER", "Vesna Halloran, Corridor Authority", 0xE8604C},
		{"CORRIDOR CONTROL", "Corridor Authority", 0xD98A7C},
		{"HADA", "Elder of the salt camps", 0xE7C9A9},
	};
	static_assert(sizeof(table) / sizeof(table[0]) == static_cast<size_t>(Speaker::Count), "one row per speaker");
	return table[static_cast<size_t>(s)];
}

void Radio::update(float dt) {
	chatterCool = std::max(0.0f, chatterCool - dt);
	if (showing) {
		shown += dt;
		if (shown >= hold) { showing = false; gap = 0.0f; }
		return;
	}
	if (queue.empty()) return;
	gap += dt;
	if (gap < queue.front().wait) return;
	cur = queue.front();
	queue.erase(queue.begin());
	showing = true;
	shown = 0.0f;
	hold = 1.5f + 0.047f * static_cast<float>(cur.text.size());
	++count;
}

const char* prologueText() {
	return "The satellites went quiet a long time ago, and the weather became the only map.\n"
		"The Corridor Authority drew lines on the wind and charged for every one of them: for height, for shade, for rain.\n"
		"The Perennial is an old garden liner with six thousand people aboard and nine years of unpaid sky.\n"
		"Once in thirty years the Shamal blows hard enough to carry a ship over the storm wall to a coast with no gates.\n"
		"It has started early. Your call sign is Wick. You are the newest pilot of Lantern Flight.";
}

const MissionInfo& missionInfo(MissionId id) {
	static const MissionInfo table[] = {
		{"CAST OFF", "Port Cinder", "05:40",
			"The Perennial leaves tonight, paid up or not. Four clamp towers still hold her cables and the harbour drones are already awake. Clear the air, cut her loose, and cover her until the land is out of sight.",
			"Shoot down the S-70 drones\nDestroy the four clamp towers\nStop the bombers", "Open sky, and no way back", 0, {0.13f, 0.72f}, 1, 330.0f, 5200},
		{"EXACT CHANGE", "Toll Spire Eleven", "09:15",
			"Every cloud that crosses this ridge pays the spire, and so does every ship. Three jammer masts on the peaks are blinding Almanac's instruments. Break them, then hold off whatever the spire sends to collect.",
			"Destroy the three jammer masts\nDefeat the interceptors", "The route is yours to choose", 1, {0.30f, 0.52f}, 2, 340.0f, 5200},
		{"MIRROR ROAD", "The Glass", "12:20",
			"Straight across the bed of the vanished sea. No cover, no shade, and a sky underneath you as well as above. The Authority runs a land-train out here with two siege guns. The liner cannot dodge.",
			"Clear the crawlers from the wrecks\nSilence both siege guns\nShoot down the bombers", "The far side of the salt", 1, {0.50f, 0.74f}, 1, 420.0f, 7000},
		{"LOW CEILING", "The Ribs", "18:50",
			"Canyon country. The plateau is wired for radar from end to end, but it cannot see down to the river. Fly the canyon alone, below the ceiling line, and put out the three relay towers that feed the net.",
			"Stay below the radar ceiling\nDestroy the three relay towers\nFight your way out", "A road nobody watches", 0, {0.47f, 0.28f}, 2, 420.0f, 5200},
		{"COLLECTOR NINE", "Lantern Keys", "17:30",
			"Sweet water and soft wind. The Perennial needs both before the storm wall. The Authority knows it, and it has sent the one collector who has never come back with an empty book.",
			"Protect the Perennial\nDefeat Collector Nine", "Your decision will be remembered", 1, {0.63f, 0.50f}, 3, 360.0f, 7500},
		{"NIGHT AUDIT", "The Countinghouse", "01:10",
			"Every debt in four hundred ports is kept in three towers on the water. Roake knows the night codes. Go in dark, put out the searchlights before anyone looks up, and burn the books.",
			"Put out the searchlights\nDestroy the three vaults\nGet clear", "Nine million accounts closed", 3, {0.76f, 0.70f}, 2, 380.0f, 7500},
		{"HARD CURRENCY", "Grey Water", "06:05",
			"The storm crossing will take more fuel than the Perennial can carry. The Authority's Third Fleet has a tanker in the middle of it. Sink the escorts. Do not scratch the tanker.",
			"Sink the four Bailiff corvettes\nSink both Writ cruisers\nKeep the tanker afloat", "Fuel for the crossing", 2, {0.76f, 0.34f}, 1, 420.0f, 9000},
		{"THE SHAMAL", "The storm wall", "23:40",
			"There is no way round it now. The liner goes into the storm at its narrowest point, and the Authority goes in after her with the largest thing it has ever built.",
			"Hold off the pursuit\nBreak the Ledger's four engines\nDestroy the vault core", "The way to the eye", 0, {0.87f, 0.52f}, 3, 460.0f, 13000},
		{"THE EYE", "Centre of the Shamal", "05:55",
			"Ten miles of morning with a wall around it. The gap is due east and closing. Four governors ring the eye, braking the wind so that it can be sold. What happens next is not an order.",
			"Reach the end of the storm", "", 1, {0.95f, 0.50f}, 4, 420.0f, 9000},
		{"OLD IRON", "Kettle Flats", "06:35",
			"The Authority has run short of pilots, so it is digging up aeroplanes instead. Hada's people found the yard: forty old fighters, a new fuel dump, and lights on all night. Go at breakfast, before the paint dries.",
			"Destroy the fuel dump\nBreak the launchers and the radar\nBeat whatever still flies", "Open job. Fly it whenever you like.", 10, {0.35f, 0.86f}, 1, 360.0f, 5600},
		{"SPEED LIMIT", "The High Toll", "11:40",
			"Three couriers are bringing the new price list for rain across the peaks. They fly higher and faster than anything else on the ridge, and they do not turn. Be in front of them. Behind them there is only noise.",
			"Shoot down the three MiG-25 couriers\nDefeat the escort", "Open job. Bring something quick.", 2, {0.29f, 0.24f}, 2, 340.0f, 5400},
		{"LAST FERRY", "Sallow Reach", "19:20",
			"Three ferries are taking a whole island somewhere else, one evening before the bailiffs arrive with the locks. They are slow, they are full, and the sea is very flat. Stay between them and everybody.",
			"Protect the ferries\nSink the two Bailiff corvettes\nStop the last raid", "Open job. At least one ferry must get away.", 20, {0.62f, 0.72f}, 3, 420.0f, 7600},
		{"THE LONG DIKE", "Low Country", "15:10",
			"It rained here for free last week, and the Authority has sent a column to take it back. If the crawlers reach the dike they will open it. There are four hundred people and one very good bakery behind it.",
			"Stop the crawlers before they reach the dike\nShoot down the Su-24 raid\nDefeat the fighters", "Open job. A big gun helps.", 23, {0.14f, 0.40f}, 1, 420.0f, 7000},
	};
	static_assert(sizeof(table) / sizeof(table[0]) == static_cast<size_t>(kMissionCount), "one row per mission");
	return table[static_cast<size_t>(id)];
}

const EndingInfo& endingInfo(Ending e) {
	static const EndingInfo table[] = {
		{"", ""},
		{"THE FAR SHORE", "The Perennial came out of the storm at noon with a torn rudder and every lamp lit.\n"
			"On the far side was a coast with no towers on it. Nobody asked for papers. Nobody asked for anything.\n"
			"Behind her the gap closed, and the governors went on turning.\n"
			"Some evenings Wick flies out as far as the wall and listens to it. There are people on the other side, waiting for a cloud.\n"
			"One day, says Samar. Not yet, says the wind."},
		{"OPEN SKY", "The wind let go, and the old liner settled on the Glass as gently as a hen on eggs. She never flew again.\n"
			"It rained for nineteen days. Children who had only read about puddles stood in them.\n"
			"For a while the Authority sent invoices. Then it sent letters. Then it stopped.\n"
			"There is a town now where the Perennial came down. It has gardens on every roof and no gate."},
		{"FIRST RAIN", "Two governors fell to a collector who had closed his book, and two to a pilot who had never opened one.\n"
			"The gap held just long enough. The Perennial went through with the rain behind her, and the rain went everywhere else.\n"
			"Afterwards somebody asked Ansel Roake what the wind had been worth.\n"
			"He thought about it for a long time. He said he had lost count."},
	};
	return table[static_cast<size_t>(e)];
}

} // namespace sg
