#include "SgTraffic.h"

#include "SgWorld.h"

namespace sg {

namespace {
// A line through the corners, with every bend rounded.
std::vector<Vec3> rounded(const std::vector<Vec3>& p, float radius) {
	std::vector<Vec3> out{p.front()};
	for (size_t i = 1; i + 1 < p.size(); ++i) {
		const Vec3 a = p[i - 1] - p[i], b = p[i + 1] - p[i];
		const float cut = std::min({radius, length(a) * 0.45f, length(b) * 0.45f});
		const Vec3 from = p[i] + normalize(a) * cut, to = p[i] + normalize(b) * cut;
		for (int k = 0; k <= 8; ++k) {
			const float t = static_cast<float>(k) / 8.0f;
			out.push_back(lerp(lerp(from, p[i], t), lerp(p[i], to, t), t));
		}
	}
	out.push_back(p.back());
	return out;
}
} // namespace

void Traffic::begin(const World& w, float towards, bool queue) {
	clear();
	if (w.scenery.fields.empty() || w.scenery.fields.front().fleet.empty()) return;
	open = true;
	e = towards;
	next = 26.0f;
	if (!queue) return;
	const AirField& f = w.scenery.fields.front();
	add(f, false);
	add(f, false);
	const Vec3 run = f.turned({e, 0.0f, 0.0f});
	for (Mover& m : movers) { // one is already on its take-off run, the other lines up behind it: both are gone when the player arrives
		m.running = true;
		m.yaw = std::atan2(run.y, run.x);
		m.age = -4.0f;
		m.pos = m.way.back() + Vec3(0.0f, 0.0f, -modelInfo(m.model).ground);
	}
	movers[0].age = 3.0f;
	movers[0].speed = 42.0f;
	movers[0].throttle = 1.0f;
	movers[0].pos += run * (f.half * 0.25f);
}

void Traffic::add(const AirField& f, bool fromHangar) {
	Mover m;
	m.model = f.fleet[count % f.fleet.size()];
	m.number = count++;
	const float corner = -e * (f.half - 18.0f), taxi = AirField::kTaxi;
	std::vector<Vec3> p;
	if (fromHangar) {
		const int sheds = f.large ? 5 : 2;
		const float x = (static_cast<float>(m.number % static_cast<uint32_t>(sheds)) - 0.5f * static_cast<float>(sheds - 1)) * (f.large ? 128.0f : 110.0f) - (f.large ? 60.0f : 0.0f);
		const float lane = f.back - (f.large ? 32.0f : 26.0f), side = -e * (f.large ? 300.0f : 125.0f);
		p = {{x, f.back + 42.0f, 0.55f}, {x, lane, 0.65f}, {side, lane, 0.65f}, {side, taxi, 0.45f}, {corner, taxi, 0.45f}};
	} else p = {{corner + e * 120.0f, taxi, 0.45f}, {corner, taxi, 0.45f}};
	p.push_back({corner, 0.0f, 0.60f});
	p.push_back({corner + e * 70.0f, 0.0f, 0.60f});
	m.way = rounded(p, 16.0f);
	for (size_t k = 0; k < m.way.size(); ++k) {
		if (k > 0) m.s.push_back(m.s.back() + distance(m.way[k], m.way[k - 1]));
		else m.s.push_back(0.0f);
		if (m.hold <= 0.0f && std::fabs(m.way[k].x - corner) < 1.0f && m.way[k].y < 60.0f + 1.0f && k > 0) { // where the line crosses y = 62
			const float back = std::max(0.0f, 62.0f - m.way[k].y);
			m.hold = m.s.back() - back - modelInfo(m.model).radius;
		}
	}
	for (Vec3& q : m.way) q = f.world(q);
	m.done = fromHangar ? 0.0f : m.s.back();
	const Vec3 d = m.way[1] - m.way[0];
	m.yaw = std::atan2(d.y, d.x);
	movers.push_back(m);
}

bool Traffic::mayEnter(const World& w, const AirField& f, const Mover& me) const {
	for (const Mover& m : movers) // the one in front has to be in the air
		if (m.number != me.number && !m.flying && m.done > m.hold + 1.0f) return false;
	if (w.strip.on) return false; // someone comes home
	if (!w.hasPlayer() || !w.player().alive) return true;
	const Unit& p = w.player();
	const Vec3 l = f.local(p.pos);
	if (w.kit.grounded && std::fabs(l.y) < 75.0f && std::fabs(l.x) < f.half + 50.0f) return false;
	return w.kit.grounded || w.kit.gear < 0.1f || length(l) > 4000.0f;
}

void Traffic::step(const World& w, float dt) {
	if (!open || w.scenery.fields.empty()) return;
	const AirField& f = w.scenery.fields.front();
	auto taxiing = [&](const Vec3& p) { const Vec3 l = f.local(p); return std::fabs(l.x) < f.half + 60.0f && std::fabs(l.y) < f.back && l.z < 15.0f; };

	// The next one leaves its hangar when nobody of the player's flight is rolling.
	bool clear = !w.hasPlayer() || !w.kit.grounded || !taxiing(w.player().pos);
	for (const Unit& u : w.units) clear = clear && !(u.alive && u.gear > 0.5f && u.id != w.playerId && taxiing(u.pos));
	next -= dt;
	size_t rolling = 0;
	for (const Mover& m : movers) rolling += m.flying ? 0 : 1;
	if (next <= 0.0f && clear && rolling < 4) {
		add(f, true);
		next = 32.0f + 6.0f * static_cast<float>(count % 3);
	}

	const Vec3 run = f.turned({e, 0.0f, 0.0f});
	for (Mover& m : movers) {
		const float stance = -modelInfo(m.model).ground, radius = modelInfo(m.model).radius;
		m.age += dt;
		if (!m.running && !m.flying) { // on the way to the runway
			const Vec3 dir(std::cos(m.yaw), std::sin(m.yaw), 0.0f);
			float want = 13.0f;
			if (m.done <= m.hold + 0.5f && !mayEnter(w, f, m)) want = std::min(want, std::max(0.0f, (m.hold - m.done) * 0.4f));
			for (const Mover& o : movers) // keep a distance to the one in front
				if (o.number < m.number && !o.running && !o.flying && o.done > 0.0f) {
					const float gap = (o.s.back() - o.done), mine = (m.s.back() - m.done); // both measured from the end of the way
					want = std::min(want, std::max(0.0f, (mine - gap - 3.2f * radius) * 0.4f));
				}
			auto giveWay = [&](const Vec3& p, float r) {
				const Vec3 to = p - m.pos;
				const float ahead = dot(to, dir);
				if (std::fabs(to.z) < 20.0f && ahead > 0.0f && ahead < 75.0f && length(to - dir * ahead) < r + radius + 4.0f) want = std::min(want, std::max(0.0f, (ahead - 2.0f * radius - r - 8.0f) * 0.4f));
			};
			if (w.hasPlayer() && w.kit.grounded) giveWay(w.player().pos, modelInfo(w.spec().model).radius);
			for (const Unit& u : w.units)
				if (u.alive && u.gear > 0.5f && u.id != w.playerId) giveWay(u.pos, 10.0f);
			want = std::min(want, 13.0f - 30.0f * std::fabs(m.turn)); // slower round a bend
			want = std::max(want, want > 0.0f && std::fabs(m.turn) > 0.05f ? 4.0f : 0.0f);
			m.speed = approach(m.speed, want, (want > m.speed ? 1.6f : 4.0f) * dt);
			m.done += m.speed * dt;
			while (m.at + 1 < m.way.size() && m.s[m.at] < m.done) ++m.at;
			const Vec3 &a = m.way[m.at - 1], &b = m.way[m.at];
			const float t = saturate((m.done - m.s[m.at - 1]) / std::max(m.s[m.at] - m.s[m.at - 1], 0.01f));
			const float heading = std::atan2(b.y - a.y, b.x - a.x), was = m.yaw;
			m.yaw += wrapPi(heading - m.yaw) * (1.0f - std::exp(-2.5f * std::max(m.speed, 0.5f) / 6.0f * dt));
			m.turn = damp(m.turn, wrapPi(heading - was), 4.0f, dt);
			m.pos = lerp(a, b, t) + Vec3(0.0f, 0.0f, stance);
			m.throttle = damp(m.throttle, want > m.speed + 1.0f ? -0.3f : -0.5f, 2.0f, dt);
			if (m.done >= m.s.back() - 0.1f) { m.running = true; m.age = 0.0f; }
		} else if (!m.flying) { // full power down the runway
			if (m.age < dt * 2.0f) { m.pos = m.way.back() + Vec3(0.0f, 0.0f, stance); m.yaw = std::atan2(run.y, run.x); }
			m.throttle = damp(m.throttle, m.age > 1.2f ? 1.0f : 0.2f, 1.6f, dt);
			const float lift = f.large ? 78.0f : 66.0f, push = lift * lift / (2.0f * (f.large ? 620.0f : 430.0f));
			if (m.age > 2.0f) m.speed += push * dt;
			m.nose = approach(m.nose, m.speed > lift * 0.88f ? 0.16f : 0.0f, 0.12f * dt);
			m.pos += run * (m.speed * dt);
			if (m.speed > lift && m.nose > 0.10f) { m.flying = true; m.age = 0.0f; ++departed; }
		} else { // away from the ground, then a turn
			const float up = m.pos.z - stance - f.level;
			m.nose = approach(m.nose, up > 900.0f ? 0.05f : 0.20f, 0.06f * dt);
			m.speed = approach(m.speed, 235.0f, 9.0f * dt);
			m.gear = approach(m.gear, up > 28.0f ? 0.0f : 1.0f, dt / 2.6f);
			m.bank = damp(m.bank, up > 420.0f && up < 1500.0f ? (m.number % 2 ? 0.55f : -0.55f) : 0.0f, 1.1f, dt);
			m.throttle = damp(m.throttle, up > 700.0f ? 0.1f : 1.0f, 1.0f, dt);
			m.yaw += std::tan(m.bank) * kGravity / std::max(m.speed, 1.0f) * dt;
			m.pos += Vec3(std::cos(m.yaw) * std::cos(m.nose), std::sin(m.yaw) * std::cos(m.nose), std::sin(m.nose)) * (m.speed * dt);
			const float ground = w.scenery.obstacle(m.pos.x, m.pos.y) + 60.0f;
			if (up > 60.0f && m.pos.z < ground) m.pos.z = damp(m.pos.z, ground, 1.5f, dt); // over the hills
			if (m.age > 45.0f) m.gone = true;
		}
		m.rot = normalize(yawRotation(m.yaw) * bodyRotation(m.nose, 0.0f, 0.0f) * bodyRotation(0.0f, m.bank, 0.0f));
	}
	movers.erase(std::remove_if(movers.begin(), movers.end(), [](const Mover& m) { return m.gone; }), movers.end());
}

} // namespace sg
