#include "SgAtmosphere.h"

namespace sg {

namespace {

// Lengths in kilometres. The constants describe the air of the Earth.
constexpr float kGround = 6360.0f, kSky = 6460.0f;
struct Medium {
	Color scatterAir, scatter, extinct; // Rayleigh only, all scattering, all losses
	float haze = 0.0f;
};

struct Air {
	static constexpr int kHeights = 24, kAngles = 48, kSuns = 16, kLayers = 8;
	float hazy;
	std::vector<Color> through; // how much light comes through from the edge of space, by height and angle
	std::vector<Color> many;    // light scattered more than once, by height and sun

	Medium at(float height) const {
		const float rayleigh = std::exp(-height / 8.0f), mie = std::exp(-height / 1.2f) * hazy, ozone = std::max(0.0f, 1.0f - std::fabs(height - 25.0f) / 15.0f);
		Medium m;
		m.scatterAir = Color(0.005802f, 0.013558f, 0.0331f) * rayleigh;
		m.haze = 0.003996f * mie;
		m.scatter = m.scatterAir + Color(m.haze, m.haze, m.haze);
		m.extinct = m.scatter + Color(0.0044f, 0.0044f, 0.0044f) * mie + Color(0.00065f, 0.001881f, 0.000085f) * ozone;
		return m;
	}
	// Distance to a sphere around the centre of the Earth, or -1.
	static float reach(float r, float up, float radius) {
		const float b = r * up, c = r * r - radius * radius, disc = b * b - c;
		if (disc < 0.0f) return -1.0f;
		const float root = std::sqrt(disc);
		return c > 0.0f ? (-b - root > 0.0f ? -b - root : -1.0f) : -b + root;
	}
	static Color fade(const Color& v) { return {std::exp(-v.r), std::exp(-v.g), std::exp(-v.b)}; }

	static Color read(const std::vector<Color>& t, int wide, int tall, float u, float v) {
		const float x = saturate(u) * static_cast<float>(wide - 1), y = saturate(v) * static_cast<float>(tall - 1);
		const int i = std::min(static_cast<int>(x), wide - 2), j = std::min(static_cast<int>(y), tall - 2);
		const float a = x - static_cast<float>(i), b = y - static_cast<float>(j);
		const Color* p = &t[static_cast<size_t>(j * wide + i)];
		return (p[0] * (1.0f - a) + p[1] * a) * (1.0f - b) + (p[wide] * (1.0f - a) + p[wide + 1] * a) * b;
	}
	// Heights are stored closer together near the ground, angles closer together near the horizon.
	Color sunlight(float r, float up) const {
		if (reach(r, up, kGround) > 0.0f) return {0.0f, 0.0f, 0.0f};
		return read(through, kAngles, kHeights, 0.5f + 0.5f * signf(up) * std::sqrt(std::fabs(up)), std::sqrt(saturate((r - kGround) / (kSky - kGround))));
	}
	Color repeated(float r, float up) const { return read(many, kSuns, kLayers, 0.5f + 0.5f * up, std::sqrt(saturate((r - kGround) / (kSky - kGround)))); }

	explicit Air(float hazeAmount) : hazy(hazeAmount) {
		for (int j = 0; j < kHeights; ++j)
			for (int i = 0; i < kAngles; ++i) {
				const float v = static_cast<float>(j) / (kHeights - 1), u = 2.0f * static_cast<float>(i) / (kAngles - 1) - 1.0f;
				const float r = kGround + v * v * (kSky - kGround), up = u * std::fabs(u), len = std::max(reach(r, up, kSky), 0.0f);
				Color sum(0.0f, 0.0f, 0.0f);
				const int steps = 32;
				for (int k = 0; k < steps; ++k) {
					const float t = (static_cast<float>(k) + 0.5f) / static_cast<float>(steps) * len;
					sum = sum + at(std::max(std::sqrt(r * r + t * t + 2.0f * r * up * t) - kGround, 0.0f)).extinct * (len / static_cast<float>(steps));
				}
				through.push_back(fade(sum));
			}
		// Light that has been scattered twice, taken as even in all directions; the rest follows as a series.
		for (int j = 0; j < kLayers; ++j)
			for (int i = 0; i < kSuns; ++i) {
				const float v = static_cast<float>(j) / (kLayers - 1), r = kGround + 0.01f + v * v * (kSky - kGround - 0.02f), sunUp = 2.0f * static_cast<float>(i) / (kSuns - 1) - 1.0f;
				const Vec3 sun(std::sqrt(std::max(1.0f - sunUp * sunUp, 0.0f)), 0.0f, sunUp);
				Color twice(0.0f, 0.0f, 0.0f), share(0.0f, 0.0f, 0.0f);
				const int dirs = 48, steps = 14;
				for (int d = 0; d < dirs; ++d) { // even directions, on a spiral
					const float z = 1.0f - 2.0f * (static_cast<float>(d) + 0.5f) / static_cast<float>(dirs), a = 2.399963f * static_cast<float>(d), s = std::sqrt(1.0f - z * z);
					const Vec3 way(std::cos(a) * s, std::sin(a) * s, z);
					const float down = reach(r, z, kGround), len = down > 0.0f ? down : std::max(reach(r, z, kSky), 0.0f), step = len / static_cast<float>(steps);
					Color left;
					for (int k = 0; k < steps; ++k) {
						const Vec3 p = Vec3(0.0f, 0.0f, r) + way * ((static_cast<float>(k) + 0.5f) * step);
						const float pr = length(p);
						const Medium m = at(std::max(pr - kGround, 0.0f));
						const Color dim = fade(m.extinct * step), got = left * m.scatter * step;
						share = share + got;
						twice = twice + got * sunlight(pr, dot(p, sun) / pr);
						left = left * dim;
					}
					if (down > 0.0f) { // light off the ground, which returns three tenths
						const Vec3 p = Vec3(0.0f, 0.0f, r) + way * len;
						const float g = saturate(dot(p, sun) / length(p));
						twice = twice + left * sunlight(kGround + 0.01f, g) * (g * 0.3f * 4.0f);
					}
				}
				twice = twice * (1.0f / (static_cast<float>(dirs) * 4.0f * kPi));
				share = share * (1.0f / static_cast<float>(dirs));
				many.push_back({twice.r / std::max(1.0f - share.r, 0.1f), twice.g / std::max(1.0f - share.g, 0.1f), twice.b / std::max(1.0f - share.b, 0.1f)});
			}
	}

	// Light arriving from direction `way` for a viewer at a height, with the sun at full strength.
	Color look(const Vec3& way, const Vec3& sun, float height) const {
		const float r = kGround + height, len = std::max(reach(r, way.z, kSky), 0.0f), c = dot(way, sun);
		const float rayleigh = 3.0f / (16.0f * kPi) * (1.0f + c * c), g = 0.76f;
		const float mie = 3.0f / (8.0f * kPi) * (1.0f - g * g) * (1.0f + c * c) / ((2.0f + g * g) * std::pow(1.0f + g * g - 2.0f * g * c, 1.5f));
		Color sum(0.0f, 0.0f, 0.0f), left;
		const int steps = 28;
		float before = 0.0f;
		for (int k = 1; k <= steps; ++k) { // short steps first: the air is thickest near the viewer
			const float q = static_cast<float>(k) / static_cast<float>(steps), t = q * q * len, step = t - before;
			const Vec3 p = Vec3(0.0f, 0.0f, r) + way * (before + 0.5f * step);
			before = t;
			const float pr = length(p), up = dot(p, sun) / pr;
			const Medium m = at(std::max(pr - kGround, 0.0f));
			const Color light = sunlight(pr, up) * (m.scatterAir * rayleigh + Color(m.haze, m.haze, m.haze) * mie) + repeated(pr, up) * m.scatter;
			sum = sum + left * light * step;
			left = left * fade(m.extinct * step);
		}
		return sum;
	}
};

float bright(const Color& c) { return 0.30f * c.r + 0.59f * c.g + 0.11f * c.b; }
float up(int j) { // sine of the elevation of a row
	const float v = 2.0f * (static_cast<float>(j) + 0.5f) / static_cast<float>(Atmosphere::kTall) - 1.0f;
	return v * std::fabs(v);
}

} // namespace

Color Atmosphere::look(const Vec3& d, float rough) const {
	const float flat = std::sqrt(d.x * d.x + d.y * d.y), sunFlat = std::max(std::sqrt(sunDir.x * sunDir.x + sunDir.y * sunDir.y), 1e-4f);
	const float c = flat > 1e-4f ? clampf((d.x * sunDir.x + d.y * sunDir.y) / (flat * sunFlat), -1.0f, 1.0f) : 0.0f;
	const float x = clampf(std::sqrt(0.5f - 0.5f * c) * static_cast<float>(kWide) - 0.5f, 0.0f, static_cast<float>(kWide - 1));
	const float y = clampf((0.5f + 0.5f * signf(d.z) * std::sqrt(std::fabs(d.z))) * static_cast<float>(kTall) - 0.5f, 0.0f, static_cast<float>(kTall - 1));
	const int i = std::min(static_cast<int>(x), kWide - 2), j = std::min(static_cast<int>(y), kTall - 2);
	const float a = x - static_cast<float>(i), b = y - static_cast<float>(j), level = saturate(rough) * static_cast<float>(kSlices - 1);
	const int s = std::min(static_cast<int>(level), kSlices - 2);
	auto slice = [&](int k) {
		const Color* p = &texels[static_cast<size_t>((k * kTall + j) * kWide + i)];
		return lerp(lerp(p[0], p[1], a), lerp(p[kWide], p[kWide + 1], a), b);
	};
	return rough <= 0.0f ? slice(0) : lerp(slice(s), slice(s + 1), level - static_cast<float>(s));
}

Color Atmosphere::ambient(const Vec3& n) const {
	const Color c = sh[0] + sh[1] * n.y + sh[2] * n.z + sh[3] * n.x + sh[4] * (n.x * n.y) + sh[5] * (n.y * n.z) + sh[6] * (3.0f * n.z * n.z - 1.0f) + sh[7] * (n.x * n.z) + sh[8] * (n.x * n.x - n.y * n.y);
	return {std::max(c.r, 0.0f), std::max(c.g, 0.0f), std::max(c.b, 0.0f)};
}

void Atmosphere::settle(Environment& e, const Color& ground) {
	++count;
	sunDir = e.sunDir;
	const float air = saturate(e.air);

	// The real sky, as bright as the palette asks for. The palette keeps a say in the colours.
	const Air real(clampf(26000.0f / std::max(e.haze, 100.0f), 0.6f, 3.0f));
	const float sunFlat = std::max(std::sqrt(sunDir.x * sunDir.x + sunDir.y * sunDir.y), 1e-4f);
	const Vec3 sunUpright(sunFlat, 0.0f, sunDir.z);
	auto way = [](float u, float z) { // direction of a texel, with the sun over +X
		const float c = 1.0f - 2.0f * u * u, flat = std::sqrt(std::max(1.0f - z * z, 0.0f));
		return Vec3(c * flat, std::sqrt(std::max(1.0f - c * c, 0.0f)) * flat, z);
	};
	std::vector<Color> sight(static_cast<size_t>(kWide * kTall));
	Color horizon(0.0f, 0.0f, 0.0f), zenith(0.0f, 0.0f, 0.0f);
	float weight = 0.0f;
	if (air > 0.0f)
		for (int j = kTall / 2; j < kTall; ++j)
			for (int i = 0; i < kWide; ++i) {
				const float u = (static_cast<float>(i) + 0.5f) / static_cast<float>(kWide), z = up(j);
				const Color c = real.look(way(u, z), sunUpright, 0.8f);
				sight[static_cast<size_t>(j * kWide + i)] = c;
				const float share = 1.0f / std::sqrt(std::max(1.0f - u * u, 0.02f)); // texels stand for unequal angles
				if (z > 0.03f && z < 0.12f && u > 0.25f) { horizon = horizon + c * share; weight += share; }
				if (j == kTall - 1) zenith = zenith + c * (1.0f / static_cast<float>(kWide));
			}
	float scale = 0.0f;
	if (weight > 0.0f) {
		horizon = horizon * (1.0f / weight);
		scale = (bright(e.horizon) + bright(e.zenith)) / std::max(bright(horizon) + bright(zenith), 1e-6f);
		horizon = horizon * scale;
		zenith = zenith * scale;
	}
	const Color oldHorizon = e.horizon, oldZenith = e.zenith, oldFog = e.fog;
	if (air > 0.0f) {
		e.zenith = lerp(oldZenith, zenith, air);
		e.horizon = lerp(oldHorizon, horizon, air);
		e.fog = lerp(oldFog, horizon * (bright(oldFog) / std::max(bright(horizon), 1e-6f)), air * 0.6f);
	}

	// What lies below shines with the light that falls on it.
	const Color skyLight = lerp(e.zenith, e.horizon, 0.45f), sunLight = e.sun * (e.sunPower * 2.57f * std::max(sunDir.z, 0.0f) * (1.0f - 0.72f * smoothstep(0.55f, 1.0f, e.cloudCover)));
	groundLight = ground * (skyLight + sunLight);

	texels.assign(static_cast<size_t>(kWide * kTall * kSlices), Color());
	for (int j = 0; j < kTall; ++j)
		for (int i = 0; i < kWide; ++i) {
			const float u = (static_cast<float>(i) + 0.5f) / static_cast<float>(kWide), z = up(j), h = std::max(z, 0.0f);
			const Vec3 d = way(u, z);
			const float s = std::max(dot(d, sunUpright), 0.0f);
			Color c = lerp(oldFog, lerp(oldHorizon, oldZenith, 1.0f - std::exp(-h * 3.6f)), smoothstep(-0.03f, 0.12f, z));
			c = c + e.sun * (e.sunPower * (std::pow(s, 5.0f) * 0.16f + std::pow(s, 48.0f) * 0.30f) * (1.0f - 0.8f * e.storm));
			if (air > 0.0f) c = lerp(c, sight[static_cast<size_t>(std::max(j, kTall / 2) * kWide + i)] * scale, air);
			c = lerp(c, groundLight, smoothstep(-0.02f, -0.22f, z));
			texels[static_cast<size_t>(j * kWide + i)] = c;
		}

	// The same sky as rougher and rougher surfaces mirror it: averages weighted by the GGX lobe.
	const Vec3 keep = sunDir;
	sunDir = normalize(sunUpright);
	for (int k = 1; k < kSlices; ++k) {
		const float rough = static_cast<float>(k) / static_cast<float>(kSlices - 1), a = rough * rough;
		const int samples = 40;
		Vec3 lobe[samples]; // the light direction around the mirror direction, and its weight in place of a length
		float w[samples];
		for (int q = 0; q < samples; ++q) {
			const float x = (static_cast<float>(q) + 0.5f) / static_cast<float>(samples), angle = 2.399963f * static_cast<float>(q);
			const float cosH = std::sqrt((1.0f - x) / (1.0f + (a * a - 1.0f) * x)), sinH = std::sqrt(std::max(1.0f - cosH * cosH, 0.0f));
			const Vec3 half(std::cos(angle) * sinH, std::sin(angle) * sinH, cosH);
			lobe[q] = half * (2.0f * cosH) - Vec3(0.0f, 0.0f, 1.0f);
			w[q] = std::max(lobe[q].z, 0.0f);
		}
		for (int j = 0; j < kTall; ++j)
			for (int i = 0; i < kWide; ++i) {
				const Vec3 n = way((static_cast<float>(i) + 0.5f) / static_cast<float>(kWide), up(j));
				const Vec3 side = normalize(cross(std::fabs(n.z) < 0.9f ? Vec3(0.0f, 0.0f, 1.0f) : Vec3(1.0f, 0.0f, 0.0f), n)), over = cross(n, side);
				Color sum(0.0f, 0.0f, 0.0f);
				float all = 0.0f;
				for (int q = 0; q < samples; ++q)
					if (w[q] > 0.0f) {
						sum = sum + look(side * lobe[q].x + over * lobe[q].y + n * lobe[q].z) * w[q];
						all += w[q];
					}
				texels[static_cast<size_t>((k * kTall + j) * kWide + i)] = sum * (1.0f / std::max(all, 1e-4f));
			}
	}
	sunDir = keep;

	// Matt surfaces gather light from half the sky; nine numbers per colour describe that very closely.
	for (Color& c : sh) c = Color(0.0f, 0.0f, 0.0f);
	const int dirs = 2048;
	for (int q = 0; q < dirs; ++q) {
		const float z = 1.0f - 2.0f * (static_cast<float>(q) + 0.5f) / static_cast<float>(dirs), a = 2.399963f * static_cast<float>(q), flat = std::sqrt(1.0f - z * z);
		const Vec3 d(std::cos(a) * flat, std::sin(a) * flat, z);
		const Color c = look(d) * (4.0f / static_cast<float>(dirs)); // 4 pi over the count, divided by pi for a matt surface
		// Each term: its constant squared times the share a cosine lobe lets through (pi, 2 pi / 3, pi / 4).
		sh[0] = sh[0] + c * (0.079577f * kPi);
		sh[1] = sh[1] + c * (0.238732f * 2.094395f * d.y);
		sh[2] = sh[2] + c * (0.238732f * 2.094395f * d.z);
		sh[3] = sh[3] + c * (0.238732f * 2.094395f * d.x);
		sh[4] = sh[4] + c * (1.193662f * 0.785398f * d.x * d.y);
		sh[5] = sh[5] + c * (1.193662f * 0.785398f * d.y * d.z);
		sh[6] = sh[6] + c * (0.099472f * 0.785398f * (3.0f * d.z * d.z - 1.0f));
		sh[7] = sh[7] + c * (1.193662f * 0.785398f * d.x * d.z);
		sh[8] = sh[8] + c * (0.298416f * 0.785398f * (d.x * d.x - d.y * d.y));
	}
}

} // namespace sg
