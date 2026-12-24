#include "SgDraw.h"

namespace sg {

DrawCmd& DrawList::push(DrawType type, const Color& c, float size) {
	DrawCmd cmd;
	cmd.type = static_cast<uint32_t>(type);
	cmd.first = static_cast<uint32_t>(points.size());
	cmd.size = size;
	cmd.r = c.r; cmd.g = c.g; cmd.b = c.b; cmd.a = c.a * globalAlpha;
	cmds.push_back(cmd);
	return cmds.back();
}

void DrawList::line(const Vec2& a, const Vec2& b, const Color& c, float thick) {
	push(DrawType::Lines, c, thick).count = 2;
	points.push_back(a);
	points.push_back(b);
}

void DrawList::polyline(const std::vector<Vec2>& pts, const Color& c, float thick, bool closed) {
	if (pts.size() < 2) return;
	push(DrawType::Lines, c, thick).count = static_cast<uint32_t>(pts.size() + (closed ? 1 : 0));
	points.insert(points.end(), pts.begin(), pts.end());
	if (closed) points.push_back(pts.front());
}

void DrawList::arc(const Vec2& ctr, float radius, float a0, float a1, const Color& c, float thick) {
	const int n = std::max(3, static_cast<int>(std::ceil(std::fabs(a1 - a0) * (4.0f + std::sqrt(std::max(radius, 0.0f)) * 0.9f))));
	push(DrawType::Lines, c, thick).count = static_cast<uint32_t>(n + 1);
	for (int i = 0; i <= n; ++i) points.push_back(ctr + dirFromAngle(lerpf(a0, a1, static_cast<float>(i) / static_cast<float>(n))) * radius);
}

void DrawList::dashedLine(const Vec2& a, const Vec2& b, const Color& c, float thick, float dash, float gap, float phase) {
	const float len = length(b - a), period = dash + gap;
	if (len < 1.0f || period < 1.0f) return;
	const Vec2 d = (b - a) * (1.0f / len);
	for (float s = -std::fmod(std::fabs(phase), period); s < len; s += period) {
		const float s0 = std::max(s, 0.0f), s1 = std::min(s + dash, len);
		if (s1 > s0) line(a + d * s0, a + d * s1, c, thick);
	}
}

void DrawList::tri(const Vec2& a, const Vec2& b, const Vec2& d, const Color& c) {
	DrawCmd& cmd = push(DrawType::Triangles, c, 0.0f);
	cmd.count = 3;
	cmd.style = static_cast<uint32_t>(Outline::Fan);
	points.push_back(a);
	points.push_back(b);
	points.push_back(d);
}

void DrawList::poly(const std::vector<Vec2>& convex, const Color& c) {
	if (convex.size() < 3) return;
	DrawCmd& cmd = push(DrawType::Triangles, c, 0.0f);
	cmd.count = static_cast<uint32_t>((convex.size() - 2) * 3);
	cmd.style = static_cast<uint32_t>(Outline::Fan);
	for (size_t i = 2; i < convex.size(); ++i) {
		points.push_back(convex[0]);
		points.push_back(convex[i - 1]);
		points.push_back(convex[i]);
	}
}

void DrawList::rect(float x, float y, float w, float h, const Color& c) {
	poly({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, c);
	cmds.back().style = static_cast<uint32_t>(Outline::None); // upright edges are sharp already
}

void DrawList::fade(float x, float y, float w, float h, const Color& c, FadeTo to) {
	if (c.a * globalAlpha < 0.004f) return;
	DrawCmd& cmd = push(DrawType::Fade, c, 0.0f);
	cmd.first = static_cast<uint32_t>(points.size());
	cmd.count = 2;
	cmd.style = static_cast<uint32_t>(to);
	points.push_back({x, y});
	points.push_back({x + w, y + h});
}

void DrawList::rectLines(float x, float y, float w, float h, const Color& c, float thick) {
	polyline({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, c, thick, true);
}

void DrawList::disc(const Vec2& ctr, float radius, const Color& c, int segments) {
	std::vector<Vec2> pts;
	pts.reserve(static_cast<size_t>(segments));
	for (int i = 0; i < segments; ++i) pts.push_back(ctr + dirFromAngle(kTau * static_cast<float>(i) / static_cast<float>(segments)) * radius);
	poly(pts, c);
}

void DrawList::band(const Vec2& ctr, float r0, float r1, float a0, float a1, const Color& c) {
	const int n = std::max(1, static_cast<int>(std::ceil(std::fabs(a1 - a0) * (3.0f + std::sqrt(std::max(r1, 0.0f)) * 0.8f))));
	DrawCmd& cmd = push(DrawType::Triangles, c, 0.0f);
	cmd.count = static_cast<uint32_t>(n * 6);
	cmd.style = static_cast<uint32_t>(Outline::Band);
	for (int i = 0; i < n; ++i) {
		const Vec2 d0 = dirFromAngle(lerpf(a0, a1, static_cast<float>(i) / static_cast<float>(n)));
		const Vec2 d1 = dirFromAngle(lerpf(a0, a1, static_cast<float>(i + 1) / static_cast<float>(n)));
		const Vec2 p0 = ctr + d0 * r0, p1 = ctr + d0 * r1, p2 = ctr + d1 * r1, p3 = ctr + d1 * r0;
		points.insert(points.end(), {p0, p1, p2, p0, p2, p3});
	}
}

void DrawList::text(float x, float y, const std::string& s, Font font, float size, const Color& c, Align align, Halo halo) {
	if (s.empty() || c.a * globalAlpha < 0.004f) return;
	DrawCmd& cmd = push(DrawType::Text, c, size);
	cmd.first = static_cast<uint32_t>(textPool.size());
	cmd.count = static_cast<uint32_t>(s.size());
	cmd.style = static_cast<uint32_t>(font) | (static_cast<uint32_t>(align) << 8) | (static_cast<uint32_t>(halo) << 16);
	cmd.x = x;
	cmd.y = y;
	textPool += s;
}

float DrawList::textWidth(const std::string& s, Font font, float size) {
	// Average advances per glyph class. Only used for wrapping and for boxes, never for alignment.
	float w = 0.0f;
	for (const char ch : s) {
		if (font == Font::Mono) w += 0.60f;
		else if (ch == ' ' || ch == '.' || ch == ',' || ch == '\'' || ch == 'i' || ch == 'l' || ch == '|' || ch == ':' || ch == '!') w += 0.30f;
		else if (ch == 'm' || ch == 'w' || ch == 'M' || ch == 'W') w += 0.86f;
		else if (ch >= 'A' && ch <= 'Z') w += 0.68f;
		else w += 0.55f;
	}
	const float k = font == Font::DataBold ? 1.06f : (font == Font::Title ? 1.12f : 1.0f);
	return w * size * k;
}

std::vector<std::string> DrawList::wrap(const std::string& s, Font font, float size, float maxWidth) {
	std::vector<std::string> lines;
	std::string cur, word;
	auto flushWord = [&]() {
		if (word.empty()) return;
		const std::string trial = cur.empty() ? word : cur + " " + word;
		if (!cur.empty() && textWidth(trial, font, size) > maxWidth) { lines.push_back(cur); cur = word; }
		else cur = trial;
		word.clear();
	};
	for (const char ch : s) {
		if (ch == ' ') flushWord();
		else if (ch == '\n') { flushWord(); lines.push_back(cur); cur.clear(); }
		else word += ch;
	}
	flushWord();
	if (!cur.empty()) lines.push_back(cur);
	return lines;
}

float DrawList::paragraph(float x, float y, float maxWidth, const std::string& s, Font font, float size, const Color& c, float lineStep, int maxChars) {
	float cy = y + size * 0.5f;
	int left = maxChars < 0 ? 1 << 30 : maxChars;
	for (const std::string& ln : wrap(s, font, size, maxWidth)) {
		if (left > 0) text(x, cy, static_cast<int>(ln.size()) <= left ? ln : ln.substr(0, static_cast<size_t>(left)), font, size, c);
		left -= static_cast<int>(ln.size());
		cy += size * lineStep;
	}
	return cy - y - size * 0.5f;
}

} // namespace sg
