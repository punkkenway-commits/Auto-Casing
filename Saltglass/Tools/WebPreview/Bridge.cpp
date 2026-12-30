// Exposes the engine-free core to JavaScript. Everything crosses as plain numbers in shared memory.
#include <cstdint>
#include <cstring>

#include "../../Source/Saltglass/Core/SgGame.h"
#include "../../Source/Saltglass/Core/SgGround.h"

#define SG_EXPORT(name) extern "C" __attribute__((export_name(#name))) 

using namespace sg;

namespace {

Game* game = nullptr;
char saveBuffer[512];
float inputs[128]; // keys, then 10 axes, then touches (see readInput)
float audioBuffer[2 * 4096];
std::vector<float> instanceData;

struct PackedVertex {
	float p[3];
	int8_t n[4];
	uint8_t c[4]; // square root of the linear colour
	uint8_t m[4]; // metal, rough, emissive / 8, detail
};
std::vector<PackedVertex> packed;
MeshData scratch;

struct MeshOut {
	uint32_t verts, vertCount, indices, indexCount;
	float x, y, z, radius;
	uint32_t solid; // indices up to here are opaque, the rest is glass
} meshOut;

uint32_t address(const void* p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
uint8_t unorm(float v) { return static_cast<uint8_t>(saturate(v) * 255.0f + 0.5f); }

// `inWorld` meshes carry world positions; they are made relative to their origin to keep precision.
const MeshOut* give(const MeshData& m, const Vec3& origin, bool inWorld = false) {
	packed.resize(m.verts.size());
	float r = 0.0f;
	for (size_t i = 0; i < m.verts.size(); ++i) {
		const MeshVertex& v = m.verts[i];
		const Vec3 p = inWorld ? v.p - origin : v.p;
		PackedVertex& o = packed[i];
		o.p[0] = p.x; o.p[1] = p.y; o.p[2] = p.z;
		o.n[0] = static_cast<int8_t>(v.n.x * 127.0f); o.n[1] = static_cast<int8_t>(v.n.y * 127.0f); o.n[2] = static_cast<int8_t>(v.n.z * 127.0f); o.n[3] = 0;
		o.c[0] = unorm(std::sqrt(std::max(v.c.r, 0.0f))); o.c[1] = unorm(std::sqrt(std::max(v.c.g, 0.0f))); o.c[2] = unorm(std::sqrt(std::max(v.c.b, 0.0f))); o.c[3] = unorm(v.c.a);
		if (v.detail == static_cast<float>(Detail::Screen)) { o.c[0] = unorm(v.c.r); o.c[1] = unorm(v.c.g); o.c[2] = unorm(v.c.b); } // a place on a display, not a colour
		o.m[0] = unorm(v.metal); o.m[1] = unorm(v.rough); o.m[2] = unorm(v.emissive / 8.0f); o.m[3] = static_cast<uint8_t>(v.detail);
		r = std::max(r, lengthSq(p));
	}
	meshOut = {address(packed.data()), static_cast<uint32_t>(packed.size()), address(m.indices.data()), static_cast<uint32_t>(m.indices.size()), origin.x, origin.y, origin.z, std::sqrt(r), static_cast<uint32_t>(m.solid ? m.solid : m.indices.size())};
	return &meshOut;
}

struct FrameOut {
	// 0: camera
	float eye[3], rot[4], fov;
	// 8: light
	float sunDir[3], sunPower, sun[3], haze, zenith[3], cloudCover, horizon[3], cloudBase, fog[3], cloudTop, water[3], night;
	// 32
	float rain, storm, heat, exposure, skyFlash, time, uiWidth, uiHeight;
	// 40: flags
	uint32_t showWorld, outdoors, sceneSerial, saveWanted, wantsMouse, nose, lightCount, screen;
	// 48: buffers
	uint32_t instances, instanceCount, fxVerts, fxQuads, cmds, cmdCount, points, text;
	// 56: four lights, position relative to the camera, radius, colour, power
	float lights[4][8];
	// 88: the instruments (Gauges), then the options for the picture
	Gauges gauges;
	uint32_t graphics, motionBlur;
} out;
static_assert(sizeof(Gauges) == 48 * sizeof(float), "read as numbers");

RawInput readInput() {
	RawInput r;
	for (size_t i = 0; i < kKeyCount; ++i) r.down[i] = inputs[i] > 0.5f;
	const float* a = inputs + kKeyCount;
	r.padLX = a[0]; r.padLY = a[1]; r.padRX = a[2]; r.padRY = a[3]; r.padLT = a[4]; r.padRT = a[5];
	r.mouseDX = a[6]; r.mouseDY = a[7];
	r.pointer = Vec2(a[8], a[9]);
	const int n = static_cast<int>(a[10]);
	for (int i = 0; i < n && i < 10; ++i) r.touches.push_back({static_cast<int>(a[11 + i * 3]), Vec2(a[12 + i * 3], a[13 + i * 3])});
	return r;
}

void put(float* d, const Vec3& v) { d[0] = v.x; d[1] = v.y; d[2] = v.z; }
void put(float* d, const Color& c) { d[0] = c.r; d[1] = c.g; d[2] = c.b; }

} // namespace

SG_EXPORT(sg_inputs) float* sg_inputs() { return inputs; }
SG_EXPORT(sg_key_count) int sg_key_count() { return static_cast<int>(kKeyCount); }
SG_EXPORT(sg_save_buffer) char* sg_save_buffer() { return saveBuffer; }
SG_EXPORT(sg_save) const char* sg_save() {
	std::strncpy(saveBuffer, game->save().c_str(), sizeof saveBuffer - 1);
	return saveBuffer;
}

SG_EXPORT(sg_start) void sg_start() {
	saveBuffer[sizeof saveBuffer - 1] = 0;
	game = new Game();
	game->start(saveBuffer);
}

SG_EXPORT(sg_frame) const FrameOut* sg_frame(float dt, float aspect, float height) {
	Game& g = *game;
	g.displayHeight = height;
	g.update(dt, readInput(), aspect);
	const Environment& e = g.light;
	put(out.eye, g.view.pos);
	out.rot[0] = g.view.rot.x; out.rot[1] = g.view.rot.y; out.rot[2] = g.view.rot.z; out.rot[3] = g.view.rot.w;
	out.fov = g.view.fov;
	put(out.sunDir, e.sunDir); out.sunPower = e.sunPower; put(out.sun, e.sun); out.haze = e.haze;
	put(out.zenith, e.zenith); out.cloudCover = e.cloudCover; put(out.horizon, e.horizon); out.cloudBase = e.cloudBase;
	put(out.fog, e.fog); out.cloudTop = e.cloudTop; put(out.water, e.water); out.night = e.night;
	out.rain = e.rain; out.storm = e.storm; out.heat = e.heat; out.exposure = e.exposure; out.skyFlash = g.fx.skyFlash;
	out.time += dt;
	out.uiWidth = g.ui.width; out.uiHeight = g.ui.height;
	out.showWorld = g.showWorld; out.outdoors = g.outdoors; out.sceneSerial = g.sceneSerial; out.saveWanted = g.saveWanted;
	out.wantsMouse = g.wantsMouse(); out.nose = g.outdoors && g.rig.seated() && g.world.hasPlayer() && g.world.player().alive && g.screen == Screen::Flying; out.nose = g.inPilotSeat() ? 2U : out.nose; out.screen = static_cast<uint32_t>(g.screen);
	if (g.saveWanted) { sg_save(); g.saveWanted = false; }
	out.gauges = g.gauges; out.graphics = static_cast<uint32_t>(g.camp.graphics); out.motionBlur = g.camp.motionBlur;
	instanceData.clear();
	if (g.showWorld)
		for (const Instance& i : g.instances) {
			const Vec3 p = i.pos - g.view.pos;
			const float f[14] = {static_cast<float>(i.model), p.x, p.y, p.z, i.rot.x, i.rot.y, i.rot.z, i.rot.w, i.scale.x, i.scale.y, i.scale.z, i.glow, i.flash, i.inside ? 1.0f : 0.0f};
			instanceData.insert(instanceData.end(), f, f + 14);
		}
	out.instances = address(instanceData.data()); out.instanceCount = static_cast<uint32_t>(instanceData.size() / 14);
	out.fxVerts = address(g.fx.verts.data()); out.fxQuads = g.showWorld ? static_cast<uint32_t>(g.fx.verts.size() / 4) : 0;
	out.cmds = address(g.ui.cmds.data()); out.cmdCount = static_cast<uint32_t>(g.ui.cmds.size());
	out.points = address(g.ui.points.data()); out.text = address(g.ui.textPool.data());
	out.lightCount = static_cast<uint32_t>(std::min<size_t>(g.fx.lights.size(), 4));
	for (uint32_t i = 0; i < 4; ++i) {
		float* l = out.lights[i];
		if (i >= out.lightCount) { std::memset(l, 0, sizeof out.lights[i]); l[3] = 1.0f; continue; }
		const FxLight& f = g.fx.lights[i];
		put(l, f.pos - g.view.pos); l[3] = f.radius; put(l + 4, f.c); l[7] = f.power;
	}
	return &out;
}

SG_EXPORT(sg_cloud_sprites) void sg_cloud_sprites(int on) { game->fx.cloudSprites = on != 0; } // off when the page draws volumetric clouds
SG_EXPORT(sg_suspend) void sg_suspend() { game->suspend(); }

// ---- Geometry
SG_EXPORT(sg_model_count) int sg_model_count() { return kModelTotal; }
SG_EXPORT(sg_flame) int sg_flame() { return static_cast<int>(ModelId::Flame); }
SG_EXPORT(sg_model) const MeshOut* sg_model(int i) { return give(modelMesh(static_cast<ModelId>(i)), Vec3()); }
// The land: nested grids around the camera. sg_land moves them and says which have changed.
SG_EXPORT(sg_land) const float* sg_land() {
	static float info[Clipmap::kLevels * 6];
	const Clipmap& land = game->ground();
	for (int l = 0; l < Clipmap::kLevels; ++l) {
		const Clipmap::Level& v = land.level(l);
		float* f = info + l * 6;
		f[0] = static_cast<float>(v.serial); f[1] = v.cell; f[2] = v.centre().x; f[3] = v.centre().y; f[4] = v.low; f[5] = v.high;
	}
	return info;
}
SG_EXPORT(sg_land_levels) int sg_land_levels() { return Clipmap::kLevels; }
struct PackedLand {
	float p[3];
	int8_t n[4];
	uint8_t mix[4];
};
SG_EXPORT(sg_land_verts) const uint32_t* sg_land_verts(int l) {
	static std::vector<PackedLand> verts;
	static uint32_t info[2];
	const std::vector<LandVertex>& from = game->ground().level(l).verts;
	verts.resize(from.size());
	for (size_t i = 0; i < from.size(); ++i) {
		const LandVertex& v = from[i];
		PackedLand& o = verts[i];
		put(o.p, v.p);
		o.n[0] = static_cast<int8_t>(v.n.x * 127.0f); o.n[1] = static_cast<int8_t>(v.n.y * 127.0f); o.n[2] = static_cast<int8_t>(v.n.z * 127.0f); o.n[3] = 0;
		for (int k = 0; k < kLayers; ++k) o.mix[k] = unorm(v.mix.w[k]);
	}
	info[0] = address(verts.data()); info[1] = static_cast<uint32_t>(verts.size());
	return info;
}
// Indices and blocks (first, count, and corners in cells), for the finest level or for the rings around it.
SG_EXPORT(sg_land_weave) const uint32_t* sg_land_weave(int finest) {
	static uint32_t info[4];
	const std::vector<uint32_t>& index = Clipmap::indices(finest != 0);
	const std::vector<Clipmap::Block>& blocks = Clipmap::blocks(finest != 0);
	static_assert(sizeof(Clipmap::Block) == 24, "read as six integers");
	info[0] = address(index.data()); info[1] = static_cast<uint32_t>(index.size()); info[2] = address(blocks.data()); info[3] = static_cast<uint32_t>(blocks.size());
	return info;
}
// What the land is painted with: four layers of eight numbers, the water line, and the map that erosion left.
SG_EXPORT(sg_paint) const float* sg_paint() {
	static float info[8 * kLayers + 8];
	const Terrain& t = game->world.scenery.terrain;
	const GroundLayer* layers = t.layers();
	for (int k = 0; k < kLayers; ++k) {
		float* f = info + k * 8;
		put(f, layers[k].a); f[3] = layers[k].rough; put(f + 4, layers[k].b); f[7] = static_cast<float>(layers[k].style);
	}
	float* f = info + 8 * kLayers;
	const Relief* r = t.relief();
	f[0] = t.hasWater() ? t.waterLevel() : -1e6f;
	f[1] = r ? static_cast<float>(r->nx) : 0.0f; f[2] = r ? static_cast<float>(r->ny) : 0.0f;
	f[3] = r ? r->x0 - 0.5f * r->cell : 0.0f; f[4] = r ? r->y0 - 0.5f * r->cell : 0.0f; f[5] = r ? r->sizeX() : 1.0f; f[6] = r ? r->sizeY() : 1.0f;
	f[7] = 0.0f;
	return info;
}
SG_EXPORT(sg_relief) const uint8_t* sg_relief() { const Relief* r = game->world.scenery.terrain.relief(); return r ? r->map.data() : nullptr; }
SG_EXPORT(sg_ground) const uint8_t* sg_ground(int size) {
	static std::vector<uint8_t> pixels;
	pixels = groundTexture(size);
	return pixels.data();
}
// The sky: a serial number, where the table is, and light by direction as nine colours.
SG_EXPORT(sg_sky) const float* sg_sky() {
	static float info[2 + 27];
	const Atmosphere& a = game->sky();
	info[0] = static_cast<float>(a.serial() * 2U + (game->outdoors ? 1U : 0U));
	for (int k = 0; k < 9; ++k) put(info + 2 + k * 3, a.harmonics()[k]);
	return info;
}
SG_EXPORT(sg_sky_table) const float* sg_sky_table() { return &game->sky().table()[0].r; }
SG_EXPORT(sg_chunk_count) int sg_chunk_count() { return static_cast<int>(game->world.scenery.chunks.size()); }
SG_EXPORT(sg_chunk) const MeshOut* sg_chunk(int i) {
	const StaticChunk& c = game->world.scenery.chunks[static_cast<size_t>(i)];
	return give(c.mesh, c.origin);
}
SG_EXPORT(sg_chunk_seen) float sg_chunk_seen(int i) { return game->world.scenery.chunks[static_cast<size_t>(i)].seen; }
SG_EXPORT(sg_chunk_lies) int sg_chunk_lies(int i) { return static_cast<int>(game->world.scenery.chunks[static_cast<size_t>(i)].lies); }
SG_EXPORT(sg_water) const MeshOut* sg_water() {
	scratch.clear();
	if (game->world.scenery.terrain.hasWater()) game->world.scenery.terrain.buildWater(scratch);
	return give(scratch, Vec3());
}
SG_EXPORT(sg_biome) int sg_biome() { return static_cast<int>(game->world.scenery.terrain.desc().biome); }

// ---- Sound
SG_EXPORT(sg_audio_prepare) void sg_audio_prepare(int rate) { game->audio.prepare(rate); }
SG_EXPORT(sg_audio) float* sg_audio(int frames) {
	game->audio.render(audioBuffer, std::min(frames, 4096));
	return audioBuffer;
}

// The sortie in progress: mission, aircraft and checkpoint, or -1. Lets a reloaded page carry on.
SG_EXPORT(sg_flight) const int* sg_flight() {
	static int out[3];
	const bool on = game->screen == Screen::Flying && game->mission;
	out[0] = on ? static_cast<int>(game->mission->id) : -1;
	out[1] = game->camp.frame;
	out[2] = on ? game->mission->checkpoint : 0;
	return out;
}
SG_EXPORT(sg_launch) void sg_launch(int mission, int frame, int stage) { game->launch(static_cast<MissionId>(mission), frame, stage); }

// ---- Shortcuts for automated screenshots
// After the page was updated under a player: from the base again, or from the last checkpoint with the landing still to come.
SG_EXPORT(sg_resume) void sg_resume(int mission, int frame, int stage) { game->launch(static_cast<MissionId>(mission), frame, stage, true); }
SG_EXPORT(sg_test_base) void sg_test_base(int mission, int frame) { game->launch(static_cast<MissionId>(mission), frame, 0, true); }
SG_EXPORT(sg_test_finish) void sg_test_finish() { game->mission->homeward = true; game->mission->finish(); }
SG_EXPORT(sg_test_auto) void sg_test_auto(int on) { game->autoFly = on != 0; game->world.playerImmortal = on == 2; }
SG_EXPORT(sg_test_go) void sg_test_go(int screen) { game->go(static_cast<Screen>(screen)); }
SG_EXPORT(sg_test_ending) void sg_test_ending(int ending) { // as if the last sortie had just been won
	game->launch(MissionId::TheEye, 1, 0);
	game->mission->ending = static_cast<Ending>(ending);
	game->mission->result = Mission::Result::Won;
}
SG_EXPORT(sg_test_unlock) void sg_test_unlock(int next) {
	for (int i = 0; i < next; ++i) game->camp.best[i] = 4 + (i * 5) % 9;
	game->camp.next = next;
}
SG_EXPORT(sg_test_look) void sg_test_look(float x, float y, float z, float yaw, float pitch) {
	game->stand = true;
	game->standAt = Vec3(x, y, z);
	game->standRot = bodyRotation(pitch, 0.0f, yaw);
}
SG_EXPORT(sg_test_tail) void sg_test_tail(float x, float y, float z, float yaw, float pitch) { sg_test_look(x, y, z, yaw, pitch); game->standRide = true; } // beside the lit engines
SG_EXPORT(sg_test_burst) void sg_test_burst(int type, float x, float y, float z) { game->burst(static_cast<Ev>(type), {x, y, z}); }
SG_EXPORT(sg_test_event) void sg_test_event(int type, float ahead, float side, float up) { // something happens beside the player
	const Unit& p = game->world.player();
	SimEvent e;
	e.type = static_cast<Ev>(type);
	e.pos = p.pos + p.rot.rotate(Vec3(ahead, side, up));
	e.to = e.pos + p.forward() * 900.0f;
	game->fx.event(e, game->world, game->view);
}
SG_EXPORT(sg_test_hull) void sg_test_hull(float left) { game->world.player().hp = game->world.player().maxHp * left; }
SG_EXPORT(sg_test_graphics) void sg_test_graphics(int choice) { game->camp.graphics = choice; }
SG_EXPORT(sg_test_view) void sg_test_view(int mode) { game->rig.change(static_cast<ViewMode>(mode)); }
