// A tiny retained 2D draw list. The HUD and every menu are written against this; Unreal replays it
// with Slate and the browser preview replays it with a 2D canvas. The virtual canvas is 1080 units high.
#pragma once

#include <string>
#include <vector>

#include "SgMath.h"

namespace sg {

enum class Font : uint8_t { Data = 0, DataBold = 1, Mono = 2, Title = 3, Body = 4 };
enum class Align : uint8_t { Left = 0, Center = 1, Right = 2 };
enum class DrawType : uint8_t { Lines = 0, Triangles = 1, Text = 2, Fade = 3 };
// Which way a fade runs out: towards one side, or from the middle outwards.
enum class FadeTo : uint8_t { Right = 0, Left = 1, Down = 2, Up = 3, Edge = 4 };
enum class Halo : uint8_t { None = 0, Dark = 1, Light = 2 }; // a soft outline that keeps text readable on any sky
// How the triangles of a filled shape are ordered, for renderers that have to soften the edges themselves:
// a fan around the first point of a convex outline, or pairs (in a, out a, out b, in a, out b, in b) along a band.
enum class Outline : uint8_t { None = 0, Fan = 1, Band = 2 };

// Plain data so other front ends can read it straight from memory.
struct DrawCmd {
	uint32_t type = 0;       // DrawType
	uint32_t first = 0;      // first point, or byte offset into the text pool
	uint32_t count = 0;      // number of points, or byte length of the text
	uint32_t style = 0;      // text: font | align << 8 | halo << 16; fade: FadeTo; triangles: Outline
	float size = 1.0f;       // line thickness or font size
	float x = 0.0f, y = 0.0f; // text anchor: vertical centre of the line
	float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
};

class DrawList {
public:
	float width = 1920.0f, height = 1080.0f;
	std::vector<DrawCmd> cmds;
	std::vector<Vec2> points;
	std::string textPool;
	float globalAlpha = 1.0f;

	void clear() { cmds.clear(); points.clear(); textPool.clear(); globalAlpha = 1.0f; }
	Vec2 center() const { return {width * 0.5f, height * 0.5f}; }

	void line(const Vec2& a, const Vec2& b, const Color& c, float thick = 1.5f);
	void polyline(const std::vector<Vec2>& pts, const Color& c, float thick = 1.5f, bool closed = false);
	void arc(const Vec2& ctr, float radius, float a0, float a1, const Color& c, float thick = 1.5f);
	void circle(const Vec2& ctr, float radius, const Color& c, float thick = 1.5f) { arc(ctr, radius, 0.0f, kTau, c, thick); }
	void dashedLine(const Vec2& a, const Vec2& b, const Color& c, float thick, float dash, float gap, float phase = 0.0f);
	void tri(const Vec2& a, const Vec2& b, const Vec2& d, const Color& c);
	void poly(const std::vector<Vec2>& convex, const Color& c);
	void rect(float x, float y, float w, float h, const Color& c);
	// A rectangle (or the ellipse inside it) whose colour melts away; two points hold its corners.
	void fade(float x, float y, float w, float h, const Color& c, FadeTo to);
	void rectLines(float x, float y, float w, float h, const Color& c, float thick = 1.5f);
	void disc(const Vec2& ctr, float radius, const Color& c, int segments = 24);
	// Filled ring segment between two radii.
	void band(const Vec2& ctr, float r0, float r1, float a0, float a1, const Color& c);
	void text(float x, float y, const std::string& s, Font font, float size, const Color& c, Align align = Align::Left, Halo halo = Halo::None);
	// Word-wrapped paragraph. Returns the height used.
	float paragraph(float x, float y, float maxWidth, const std::string& s, Font font, float size, const Color& c, float lineStep = 1.45f, int maxChars = -1);

	static float textWidth(const std::string& s, Font font, float size);
	static std::vector<std::string> wrap(const std::string& s, Font font, float size, float maxWidth);

private:
	DrawCmd& push(DrawType type, const Color& c, float size);
};

} // namespace sg
