// The small things of an air base. See SgAirbaseKit.cpp.
#pragma once

#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "SgScenery.h"

namespace sg {

// Places are in the axes of the base (X along the runway, Y towards the apron), yaw 0 looks along X.
class AirbaseKit {
public:
	AirbaseKit(const Quat& turn, const Vec3& centre, uint32_t seed);
	void finish(std::vector<StaticChunk>& out);

	Rng r;

	void lamp(const Vec3& p, const Color& c, float power);
	void sign(const Vec3& p, float yaw, const std::string& text, const Color& board, const Color& ink);
	void glideLamp(const Vec3& p, float yaw, const Color& c);
	void cableHouse(const Vec3& p, float yaw);
	void aerials(const Vec3& p, float yaw);
	void cone(const Vec3& p);
	void extinguisher(const Vec3& p, float yaw);
	void person(const Vec3& p, float yaw, int job);
	void ladder(const Vec3& p, float yaw, float high);
	void generator(const Vec3& p, float yaw, const Color& c);
	void trolley(const Vec3& p, float yaw, ModelId store, int count);
	void tug(const Vec3& p, float yaw, const Color& c);
	void lorry(const Vec3& p, float yaw, const Color& c, int kind);
	void car(const Vec3& p, float yaw, const Color& c);
	void blastWall(const Vec3& p, float yaw, float half);
	void mast(const Vec3& p, float yaw, float high, bool flood);
	void gate(const Vec3& p, float yaw);
	void waterTower(const Vec3& p);
	void boxes(const Vec3& p, float yaw, int n);
	void bench(const Vec3& p, float yaw);

private:
	struct Cell { int x = 0, y = 0; MeshData mesh; };
	std::vector<std::unique_ptr<Cell>> cells;
	Quat turn;
	Vec3 centre;

	MeshBuilder at(const Vec3& p, float yaw = 0.0f); // builds around p, in the square that p lies in
	static void wheel(MeshBuilder& b, const Vec3& c, float rad, float half);
};

} // namespace sg
