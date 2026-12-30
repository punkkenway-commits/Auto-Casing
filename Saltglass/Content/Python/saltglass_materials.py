"""Builds the materials of SALTGLASS in /Game/Materials.

The editor runs this by itself when the materials are missing or older than this file (init_unreal.py).
By hand: Tools > Execute Python Script, or, without opening the editor,

    UnrealEditor-Cmd Saltglass.uproject -run=pythonscript -script="saltglass_materials.py" -AllowCommandletRendering

Every surface is one Custom node of shader code between plain inputs and the material's outputs.
Source/Saltglass/Unreal/SgMeshSection.h lists what the vertices carry; SgDirector.cpp sets the parameters.
Positions arrive in centimetres; the code works in metres.
"""
import hashlib
import os
import re

import unreal

FOLDER = '/Game/Materials'
STAMP = 'SaltglassStamp'


# ---- Shader code ------------------------------------------------------------------------------------

# The colour of the sky by direction, from the table that the core works out for air (Core/SgAtmosphere.h).
SKY_CODE = '''
struct FSgSky
{
	float3 SunDir;
	float Lightning;
	float3 Look(Texture2D Tex, SamplerState TexSampler, float3 D)
	{
		float F = length(D.xy) * max(length(SunDir.xy), 0.0001), C = F > 0.00001 ? clamp(dot(D.xy, SunDir.xy) / F, -1.0, 1.0) : 0.0;
		float V = clamp(0.5 + 0.5 * sign(D.z) * sqrt(abs(D.z)), 0.5 / 64.0, 63.5 / 64.0);
		return Texture2DSampleLevel(Tex, TexSampler, float2(sqrt(0.5 - 0.5 * C), V / 6.0), 0.0).rgb + float3(0.55, 0.65, 0.85) * Lightning * (0.35 + 0.65 * max(D.z, 0.0));
	}
};
FSgSky Sky;
Sky.SunDir = SunDir; Sky.Lightning = Lightning;
'''

# Everything solid but the ground: plated metal, and walls with windows, told apart by Kind.y.
SURFACE_CODE = '''
struct FSgRooms
{
	float Hash(float2 P)
	{
		return frac(sin(dot(P, float2(12.9898, 78.233))) * 43758.5453);
	}
	// Interior mapping: behind each pane lies a room that is not there. The line of sight is followed to the
	// wall, floor or ceiling that it meets first. P: place on the pane, D: direction (right, up, inwards).
	float3 Look(float2 P, float3 D, float2 Cell, float On, float Night, float3 Daylight)
	{
		float3 Size = float3(3.4, 3.8, 4.6), T = (float3(D.x > 0.0 ? Size.x : 0.0, D.y > 0.0 ? Size.y : 0.0, Size.z) - float3(P, 0.0)) / D;
		float S = Hash(Cell + 17.0), K = min(T.x, min(T.y, T.z));
		float3 Q = float3(P, 0.0) + D * K, Walls = lerp(lerp(float3(0.62, 0.54, 0.42), float3(0.40, 0.50, 0.52), Hash(Cell + 3.0)), float3(0.66, 0.42, 0.32), step(0.8, S)), C;
		if (K == T.z)
		{
			C = Walls * (0.92 - 0.55 * step(abs(Q.x - 0.8 - 1.6 * S), 0.45) * step(Q.y, 2.2)); // with a door
		}
		else if (K == T.x)
		{
			C = Walls * 0.72;
		}
		else
		{
			C = D.y > 0.0 ? float3(0.80, 0.80, 0.80) : float3(0.24, 0.16, 0.10);
		}
		// Something stands in the room: a shelf, a table, a screen.
		float H = (1.2 + 2.4 * Hash(Cell + 9.0)) / D.z;
		float3 At = float3(P, 0.0) + D * H;
		if (H < K && At.y < 0.5 + 1.5 * Hash(Cell + 5.0) && abs(At.x - 0.6 - 2.2 * Hash(Cell + 7.0)) < 0.55)
		{
			C = Walls * float3(0.30, 0.26, 0.24);
			Q = At;
		}
		float3 ToLamp = Q - float3(Size.x * 0.5, Size.y - 0.3, Size.z * 0.5);
		float3 Lamp = lerp(float3(1.0, 0.66, 0.30), float3(0.75, 0.88, 1.0), step(0.78, Hash(Cell + 21.0))) * On, Day = Daylight * exp(-Q.z * 0.45);
		C *= Lamp * (0.10 + 2.3 * Night) * 1.5 / (1.0 + 0.55 * dot(ToLamp, ToLamp)) + Day;
		float Blind = step(Size.y * (0.78 - 0.45 * Hash(Cell + 13.0) * step(0.55, Hash(Cell + 11.0))), P.y); // some blinds are half down
		return lerp(C, float3(0.70, 0.64, 0.52) * (Day * 1.4 + Lamp * (0.02 + 0.45 * Night)), Blind);
	}
};
FSgRooms Rooms;
float3 L = Local * 0.01, Base = Paint * Paint, Normal = normalize(WorldNormal);
float Metal = Coat.x, Dist = length(World - Eye) * 0.01, Rough = max(Coat.y, 0.06);
float3 Shine = Base * Kind.x * Glow;
int Detail = (int)(Kind.y + 0.5);

if (Detail == 1) // plated metal
{
	float3 Q = abs(frac(L * float3(0.62, 0.9, 0.9)) - 0.5), W = fwidth(L) * 1.2 + 0.012;
	float Seam = smoothstep(0.0, W.x, 0.5 - Q.x), Clear = 1.0 - smoothstep(20.0, 130.0, Dist);
	Base *= lerp(1.0, 0.72 + 0.28 * Seam, Clear * 0.8) * (0.93 + 0.14 * Texture2DSample(Noise, NoiseSampler, L.xy * 0.13 + L.z * 0.1).g);
	Rough = clamp(Rough + (Texture2DSample(Noise, NoiseSampler, L.xz * 0.21).r - 0.5) * 0.18, 0.08, 1.0);
	float3 Facing = abs(LocalNormal);
	float2 Side = Facing.z > max(Facing.x, Facing.y) ? L.xy : (Facing.x > Facing.y ? L.yz : L.xz);
	float4 Photo = Texture2DSample(Steel, SteelSampler, Side / 2.3) - 0.5;
	Base *= 1.0 + Photo.a * 3.0 * Clear;
	Rough = clamp(Rough + Photo.b * 0.8 * Clear, 0.08, 1.0);
}
else if (Detail == 2 && abs(LocalNormal.z) < 0.5) // walls with windows
{
	bool Across = abs(LocalNormal.x) > abs(LocalNormal.y);
	float2 U = (Across ? L.yz : L.xz) / float2(3.4, 3.8), F = frac(U);
	float2 Cell = floor(U) + floor(Paint.rg * 90.0);
	float Pane = step(0.22, F.x) * step(F.x, 0.80) * step(0.28, F.y) * step(F.y, 0.78);
	float Lit = step(0.52, Rooms.Hash(Cell)), Away = smoothstep(900.0, 3500.0, Dist);
	float3 Inside = float3(1.0, 0.66, 0.30) * lerp(Lit, 0.45, Away) * (0.05 + 1.5 * Night);
	if (Pane > 0.5 && Dist < 1500.0)
	{
		float3 D = normalize(L - LocalEye * 0.01);
		float3 Way = float3(Across ? D.y : D.x, D.z, max(-dot(D, normalize(float3(LocalNormal.xy, 0.0))), 0.02)) + 0.0001;
		Inside = lerp(Rooms.Look(F * float2(3.4, 3.8), Way, Cell, Lit, Night, Daylight), Inside, smoothstep(500.0, 1500.0, Dist));
	}
	Pane = lerp(Pane, 0.30, Away);
	Base = lerp(Base, float3(0.03, 0.05, 0.06), Pane * 0.8);
	Rough = lerp(Rough, 0.12, Pane);
	Shine += Inside * Pane;
}
else if (Detail == 3) // painted aircraft skin
{
	// Panels follow the frames: seams across the body, others along it, moved from strip to strip.
	float3 Wide3 = max(fwidth(L), 0.0001), A = abs(LocalNormal);
	bool OnSide = A.y > max(A.x, A.z);
	float2 U = OnSide ? L.xz : L.xy, Wide = OnSide ? Wide3.xz : Wide3.xy;
	bool Stealth = Coat.x > 0.05;
	if (Stealth)
	{
		U.x += 0.90 * abs(L.y); // every edge runs parallel to the front of the wing, and sends its echo elsewhere
	}
	float Across = U.y / 0.80, Strip = floor(Across), Len = 1.3 + 2.2 * Rooms.Hash(float2(Strip, 8.0));
	float Along = (U.x + 3.0 * Rooms.Hash(float2(Strip, 3.0))) / Len;
	if (Stealth && Rooms.Hash(float2(Strip, floor(Along + 0.5))) > 0.45)
	{
		Along += abs(frac(U.y / 0.40) - 0.5) * 0.16 / Len; // some are cut like saw teeth
	}
	float2 Cell = floor(float2(Along, Across)), F = frac(float2(Along, Across));
	float2 Gap = min(F, 1.0 - F) * float2(Len, 0.80), Edge = 1.0 - smoothstep(0.004, 0.010 + Wide * 1.1, Gap);
	Edge *= saturate(0.012 / Wide); // seams fade before they get thinner than a pixel
	float Pixel = max(Wide.x, Wide.y), Seam = max(Edge.x, Edge.y), Close = 1.0 - smoothstep(0.004, 0.016, Pixel);
	float Rivets = 0.0;
	if (Close > 0.0) // fasteners: a row on each side of every seam, and rows along the frames and stringers beneath
	{
		// A head smaller than a pixel darkens that pixel by its share.
		float Head = 0.0065, Soft = max(Head, Pixel * 0.75), Share = min(Head * Head / (Pixel * Pixel) * 1.4, 1.0);
		float2 Rib = abs(frac(float2(U.x / 0.52, U.y / 0.40 + 0.5)) - 0.5) * float2(0.52, 0.40);
		float2 Row = min(abs(Gap - 0.030), Stealth ? 9.0 : 0.5 * float2(0.52, 0.40) - Rib), Dot = abs(frac(U.yx / 0.045) - 0.5) * 0.045;
		float2 Off = float2(length(float2(Row.x, Dot.x)), length(float2(Row.y, Dot.y)));
		Rivets = Close * Share * (1.0 - smoothstep(Soft * 0.6, Soft * 1.3, min(Off.x, Off.y))) * (Stealth ? 0.35 : 1.0);
	}
	if (Rooms.Hash(Cell + 57.0) > 0.70) // a hatch with rounded corners and fasteners around it
	{
		float2 Q = abs((F - 0.5) * float2(Len, 0.80)) - float2(min(Len * 0.25, 0.30), 0.17);
		Q.x += Stealth ? abs(frac(U.y / 0.17) - 0.5) * 0.07 : 0.0;
		float Rim = length(max(Q, 0.0)) + min(max(Q.x, Q.y), 0.0) - 0.045;
		Seam = max(Seam, (1.0 - smoothstep(0.003, 0.007 + Pixel, abs(Rim))) * min(0.008 / Pixel, 1.0) * 0.85);
		Seam = max(Seam, Close * 0.5 * step(abs(Rim + 0.022), 0.005) * step(frac((U.x + U.y) / 0.06), 0.2));
	}
	float Tone = Rooms.Hash(Cell + 31.0), Dirt = Texture2DSample(Noise, NoiseSampler, float2(L.x * 0.05, U.y * 0.9)).r, Spot = Texture2DSample(Noise, NoiseSampler, U * 0.35).g;
	Base *= (1.0 - 0.45 * Seam) * (1.0 - 0.38 * Rivets) * ((Stealth ? 0.955 : 0.93) + (Stealth ? 0.09 : 0.14) * Tone) * (0.88 + 0.24 * Dirt);
	// Oil and soot leave the seams and are drawn out by the wind; hands, boots and tools leave their marks.
	float Behind = frac(Along) * Len, Streak = Texture2DSample(Noise, NoiseSampler, float2(U.x * 0.09, U.y * 2.7)).g;
	float Smear = smoothstep(0.52, 0.80, Streak) * exp(-min(Behind, Len - Behind) * 2.2);
	Base *= lerp(1.0, float3(0.66, 0.63, 0.58), Smear * 0.75);
	float2 Turned = float2(U.x * 0.94 + U.y * 0.34, U.y * 0.94 - U.x * 0.34);
	float Scratch = Close * smoothstep(0.74, 0.86, Texture2DSample(Noise, NoiseSampler, Turned * float2(0.7, 19.0)).r) * smoothstep(0.50, 0.72, Texture2DSample(Noise, NoiseSampler, U * 0.61 + 0.3).g);
	// Paint chips at the edges of panels and bare metal looks through.
	float Chip = Stealth ? 0.0 : smoothstep(0.60, 0.70, Texture2DSample(Noise, NoiseSampler, U * 5.3).a) * (1.0 - smoothstep(0.004, 0.030, min(Gap.x, Gap.y))) * step(0.55, Rooms.Hash(Cell + 23.0)) * Close;
	Base = lerp(Base, 0.42, Chip * 0.75);
	Metal = lerp(Metal, 0.85, Chip * 0.75);
	Base *= 1.0 + 0.16 * Scratch;
	Rough += 0.14 * Smear - 0.10 * Scratch - 0.15 * Chip;
	if (Stealth) // the coating is laid on in sheets, each catching the light a little differently
	{
		float Grain = Texture2DSample(Noise, NoiseSampler, U * 3.1).a - 0.5;
		Rough += Grain * 0.10 * Close + (Rooms.Hash(Cell + 77.0) - 0.5) * 0.10;
		Metal += (Rooms.Hash(Cell + 41.0) - 0.5) * 0.10;
		Base *= 1.0 + 0.05 * Grain * Close;
	}
	// Seams lie a little deeper than the skin: the slope of that height, measured on the screen, tilts the normal.
	float Height = -0.0045 * Seam + 0.0016 * Rivets - 0.0004 * Scratch + 0.0012 * (Tone - 0.5) + 0.0016 * (Texture2DSample(Noise, NoiseSampler, U * 1.1).r - 0.5) * Close + 0.0010 * (Spot - 0.5) * Close;
	float3 Dx = ddx(World) * 0.01, Dy = ddy(World) * 0.01, Rx = cross(Dy, Normal), Ry = cross(Normal, Dx);
	float Area = dot(Dx, Rx);
	float3 Tilted = abs(Area) * Normal - sign(Area) * (ddx(Height) * Rx + ddy(Height) * Ry);
	Normal = dot(Tilted, Tilted) > 1.0e-20 ? normalize(Tilted) : Normal;
	Base = lerp(Base, Base * float3(0.80, 0.78, 0.74), smoothstep(0.55, 0.9, Spot) * 0.5); // grime
	Base = lerp(Base, dot(Base, 0.33) * 1.25, smoothstep(0.62, 0.30, Spot) * 0.10); // bleached by the sun
	Rough = clamp(Rough + (Spot - 0.5) * 0.22 + (Tone - 0.5) * 0.08 + Seam * 0.2, 0.12, 1.0);
}
else if (Detail == 4) // metal that has been hot: straw, violet and blue bands
{
	float Heat = Texture2DSample(Noise, NoiseSampler, float2(L.x * 0.32, atan2(L.z, L.y) * 0.6)).r * 0.7 + 0.35 * frac(L.x * 0.37);
	float3 Tint = lerp(float3(1.0, 0.90, 0.74), lerp(float3(0.82, 0.72, 0.84), float3(0.66, 0.78, 0.95), smoothstep(0.55, 0.8, Heat)), smoothstep(0.35, 0.6, Heat));
	Base = lerp(dot(Base, float3(0.30, 0.59, 0.11)), Base, 0.42) * lerp(1.0, Tint, 0.34) * (0.85 + 0.3 * Texture2DSample(Noise, NoiseSampler, L.xy * float2(0.5, 3.0)).g);
	float4 Photo = Texture2DSample(Steel, SteelSampler, float2(atan2(L.z, L.y) * 0.8, L.x * 0.7)) - 0.5;
	Base *= 1.0 + Photo.a * 0.9;
	Rough = clamp(Rough - 0.12 + (Heat - 0.5) * 0.25 + Photo.b * 0.5, 0.16, 1.0);
}
else if (Detail == 7) // a display that is switched on
{
	/*SCREEN*/Shine = float3(0.02, 0.10, 0.09);
	Base = 0.006;
	Rough = 0.10;
	Metal = 0.0;
}
else if (Detail == 8) // the painted floor of the hangar: worn, and a little wet, so that it mirrors what stands on it
{
	float2 Slab = abs(frac(L.xy / 6.0) - 0.5) * 6.0, Pixel = fwidth(L.xy);
	float Joint = 1.0 - smoothstep(0.012, 0.030 + max(Pixel.x, Pixel.y), 3.0 - max(Slab.x, Slab.y));
	float Wear = Texture2DSample(Noise, NoiseSampler, L.xy / 9.0).r, Stain = Texture2DSample(Noise, NoiseSampler, L.yx / 23.0).g;
	Base *= (0.80 + 0.35 * Wear) * (1.0 - 0.45 * Joint) * lerp(1.0, 0.72, smoothstep(0.60, 0.85, Stain));
	Rough = clamp(0.20 + 0.40 * smoothstep(0.35, 0.75, Wear) + 0.15 * Texture2DSample(Noise, NoiseSampler, L.xy / 1.7).r - 0.18 * smoothstep(0.62, 0.8, Stain), 0.06, 0.9);
	float4 Photo = Texture2DSample(Concrete, ConcreteSampler, L.xy / 3.0) - 0.5;
	Base *= 1.0 + Photo.a * 1.6;
	Rough = clamp(Rough + Photo.b * 0.5, 0.06, 0.9);
	Normal = normalize(Normal + float3(Photo.rg, 0.0) * 0.5 * step(0.7, Normal.z));
}
else if (Detail == 9) // tarmac and concrete in the open: stones, patches, sealed cracks; paint on it wears off
{
	float2 U = L.xy, Tile = float2(9.0, 5.5), Cell = floor(U / Tile), Q = abs(frac(U / Tile) - 0.5) * Tile;
	float Close = 1.0 - smoothstep(25.0, 160.0, Dist), Middle = 1.0 - smoothstep(200.0, 1100.0, Dist);
	float Fine = Texture2DSample(Noise, NoiseSampler, U / 1.3).r, Mid = Texture2DSample(Noise, NoiseSampler, U / 7.0).g, Wide = Texture2DSample(Noise, NoiseSampler, U / 43.0).r, Run = Texture2DSample(Noise, NoiseSampler, U.yx / 23.0).r;
	float H = Rooms.Hash(Cell), Painted = smoothstep(0.30, 0.38, dot(Base, float3(0.3, 0.6, 0.1)));
	float Edge = max(Q.x - 4.5 * (0.35 + 0.5 * frac(H * 17.0)), Q.y - 2.75 * (0.4 + 0.45 * frac(H * 31.0)));
	float Mended = step(0.86, H) * step(Edge, 0.0) * (1.0 - Painted), Seal = step(0.86, H) * (1.0 - smoothstep(0.03, 0.07 + fwidth(U.x), abs(Edge)));
	float Crack = (1.0 - smoothstep(0.004, 0.009 + fwidth(Run), abs(Run - 0.5))) * smoothstep(0.56, 0.70, Wide);
	Base = lerp(Base, float3(0.055, 0.057, 0.062), Painted * smoothstep(0.50, 0.66, Fine * 0.55 + Mid * 0.45) * 0.75 * Middle);
	Base *= lerp(1.0, (0.83 + 0.34 * Mid) * (0.87 + 0.26 * Wide), Middle) * (1.0 + (Fine - 0.5) * 0.7 * Close) * (1.0 - 0.38 * Mended * Middle) * (1.0 - 0.42 * max(Crack, Seal) * (1.0 - Painted) * Middle);
	Rough = clamp(Rough - 0.22 * Mended + (Fine - 0.5) * 0.3 * Close - 0.35 * Crack, 0.25, 1.0);
	// Photographs of tarmac and concrete, twice as large the second time, so that they neither blur nor repeat.
	float Pale = smoothstep(0.09, 0.17, dot(Paint * Paint, float3(0.3, 0.6, 0.1))), Tight = 1.0 - smoothstep(12.0, 70.0, Dist), Loose = 1.0 - smoothstep(60.0, 420.0, Dist);
	float4 Photo = lerp(Texture2DSample(Tarmac, TarmacSampler, U / 2.7), Texture2DSample(Concrete, ConcreteSampler, U / 4.1), Pale) - 0.5;
	float4 Broad = lerp(Texture2DSample(Tarmac, TarmacSampler, U.yx / 17.0 + 0.3), Texture2DSample(Concrete, ConcreteSampler, U.yx / 23.0 + 0.3), Pale) - 0.5;
	Base *= max(1.0 + lerp(1.1, 2.4, Pale) * (Photo.a * Tight + 0.7 * Broad.a * Loose), 0.2);
	Rough = clamp(Rough + (Photo.b * Tight + 0.5 * Broad.b * Loose) * 0.7, 0.25, 1.0);
	Normal = normalize(Normal + float3(Photo.rg * Tight + 0.5 * Broad.gr * Loose, 0.0) * lerp(1.3, 2.2, Pale) * step(0.7, Normal.z));
}

OutMetal = saturate(Metal);
OutRough = Rough;
OutNormal = Normal;
OutShine = lerp(Shine, float3(2.4, 1.5, 0.8), Flash * 0.30); // struck a moment ago
return saturate(Base) * (1.0 - 0.30 * Flash);
'''

# The live displays of a cockpit, drawn from the numbers in sg::Gauges. The browser preview draws the same ones.
DISPLAY_CODE = '''
struct FSgDisplays
{
	float Time;
	float4 Gauge[4];
	float4 Contact[8];
	float Letter(float2 P, int K) { // P: 0..1 across a letter, y down
		static const int Font[36] = { 0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF, 0x7BED, 0x6BAE, 0x7927, 0x6B6E, 0x79A7, 0x79A4, 0x796F, 0x5BED, 0x7497, 0x126F, 0x5BAD, 0x4927, 0x5FED, 0x6B6D, 0x7B6F, 0x7BE4, 0x7B79, 0x7BAD, 0x79CF, 0x7492, 0x5B6F, 0x5B6A, 0x5B7D, 0x5AAD, 0x5A92, 0x72A7 };
		int2 Q = int2(floor(P * float2(3.0, 5.0)));
		if (K < 0 || Q.x < 0 || Q.y < 0 || Q.x > 2 || Q.y > 4) return 0.0;
		return float((Font[K] >> (14 - Q.y * 3 - Q.x)) & 1);
	}
	float Number(float2 P, float2 At, float Size, float V, int Digits) { // At: the left end of its middle line
		P = (P - At) / Size + float2(0.0, 0.5);
		int I = int(floor(P.x / 0.76));
		if (I < 0 || I >= Digits || P.y < 0.0 || P.y > 1.0) return 0.0;
		int N = int(abs(V) + 0.5);
		for (int K = Digits - 1; K > I; --K) N /= 10;
		return Letter(float2((P.x - float(I) * 0.76) / 0.6, P.y), N % 10);
	}
	float Words(float2 P, float2 At, float Size, int4 Wide) {
		P = (P - At) / Size + float2(0.0, 0.5);
		int I = int(floor(P.x / 0.76));
		return I < 0 || I > 3 || P.y < 0.0 || P.y > 1.0 ? 0.0 : Letter(float2((P.x - float(I) * 0.76) / 0.6, P.y), Wide[I]);
	}
	float Ring(float2 P, float Rad, float Wide) { return smoothstep(Wide, Wide * 0.4, abs(length(P) - Rad)); }
	float Bar(float2 P, float2 Aa, float2 B, float Wide) { float2 D = B - Aa, Q = P - Aa; return smoothstep(Wide, Wide * 0.4, length(Q - D * clamp(dot(Q, D) / dot(D, D), 0.0, 1.0))); }
	float Outline(float2 P, float2 Col, float2 H, float Wide) { float2 Q = abs(P - Col) - H; return smoothstep(Wide, Wide * 0.4, abs(max(Q.x, Q.y))); }
	float Block(float2 P, float2 Col, float2 H) { float2 Q = abs(P - Col) - H; return step(max(Q.x, Q.y), 0.0); }
	float3 Horizon(float2 P, float Span) { // attitude: sky, ground and a ladder. P from the middle, y down
		float Col = cos(Gauge[0].y), S = sin(Gauge[0].y); float2 Q = float2(Col * P.x + S * P.y, -S * P.x + Col * P.y); // the horizon tilts against the bank
		float Up = Gauge[0].x - Q.y * Span;
		float3 K = Up > 0.0 ? lerp(float3(0.05, 0.22, 0.42), float3(0.02, 0.08, 0.20), clamp(Up, 0.0, 1.0)) : lerp(float3(0.20, 0.11, 0.045), float3(0.08, 0.045, 0.02), clamp(-Up, 0.0, 1.0));
		K += float3(0.8, 0.8, 0.8) * smoothstep(0.012, 0.004, abs(Up) / Span);
		float Rung = 0.1745, Close = abs(frac(Up / Rung + 0.5) - 0.5) * Rung / Span;
		return K + float3(0.7, 0.7, 0.7) * smoothstep(0.008, 0.003, Close) * step(abs(Q.x), 0.11) * step(0.05, abs(Up));
	}
	// ---- Round instruments and the special displays of single types. The same text serves the browser and Unreal.
	float Mark(float2 M, float From, float Span, int N, float R0, float R1, float Wide) { // N + 1 strokes on a round scale
		float A = atan2(M.x, -M.y), L = length(M), T = (A - From) / Span * float(N);
		if (Span < 6.2 && T < -0.3) T += 6.2832 / Span * float(N);
		if (Span < 6.2 && T > float(N) + 0.4) T -= 6.2832 / Span * float(N);
		if (T < -0.4 || T > float(N) + 0.4) return 0.0;
		return smoothstep(Wide, Wide * 0.4, abs(frac(T + 0.5) - 0.5) / float(N) * Span * L) * step(R0, L) * step(L, R1);
	}
	float Hand(float2 M, float A, float Long, float Wide) { float2 D = float2(sin(A), -cos(A)); return Bar(M, D * -0.09, D * Long, Wide); }
	float3 Dial(float2 M, float V, int N, int Less, int Step, float From, float Span, int First) { // numbers First, First + Step ... and a white hand
		const float3 W = float3(0.80, 0.84, 0.82);
		float3 Col = float3(0.010, 0.011, 0.012) + W * (Mark(M, From, Span, N, 0.375, 0.465, 0.009) + 0.7 * Mark(M, From, Span, N * Less, 0.425, 0.465, 0.005));
		for (int I = 0; I <= N; ++I) {
			if (Span > 6.2 && I == N) continue;
			float A = From + Span * float(I) / float(N); int K = First + I * Step, Digits = K > 9 ? 2 : 1;
			Col += W * Number(M, float2(sin(A), -cos(A)) * 0.300 - float2(Digits > 1 ? 0.056 : 0.026, 0.0), 0.085, float(K), Digits);
		}
		float A = From + Span * clamp(V, 0.0, 1.02), H = Hand(M, A, 0.36, 0.016);
		return lerp(Col, W * 1.15, H) * (1.0 - smoothstep(0.052, 0.046, length(M)) * 0.9);
	}
	float3 Special(float2 P, int Kind) {
		const float3 G = float3(0.20, 0.95, 0.48), C = float3(0.28, 0.78, 0.98), A = float3(1.0, 0.66, 0.18), R = float3(1.0, 0.18, 0.12), W = float3(0.80, 0.84, 0.82);
		float3 Col = float3(0.008, 0.009, 0.010); float2 M = P - 0.5; float L = length(M), Turn = 6.2832, Rpm = 0.72 + 0.28 * Gauge[1].y;
		float Course = Gauge[0].z, Degrees = frac(Course / Turn + 1.0) * 360.0, Rise = Gauge[0].w / 3.6 * sin(Gauge[0].x);
		if (Kind == 6) { // eastern attitude director: the ball moves with pitch alone, a small aircraft on it banks
			float Up = Gauge[0].x - M.y * 1.7, Rung = abs(frac(Up / 0.1745 + 0.5) - 0.5) * 0.1745 / 1.7;
			Col = Up > 0.0 ? float3(0.10, 0.30, 0.46) : float3(0.26, 0.15, 0.07);
			Col += W * (smoothstep(0.012, 0.004, abs(Up) / 1.7) + 0.6 * smoothstep(0.007, 0.003, Rung) * step(abs(M.x), 0.09));
			float Co = cos(Gauge[0].y), Si = sin(Gauge[0].y); float2 Q = float2(Co * M.x + Si * M.y, -Si * M.x + Co * M.y);
			float Plane = max(Bar(Q, float2(-0.27, 0.0), float2(0.27, 0.0), 0.016), max(Bar(Q, float2(0.0, 0.0), float2(0.0, -0.075), 0.014), smoothstep(0.040, 0.030, length(Q))));
			Col = lerp(Col, A, Plane);
			Col = lerp(Col, float3(0.012, 0.013, 0.014), smoothstep(0.365, 0.375, L));
			Col += W * Mark(M, 0.7854, 4.7124, 18, 0.385, 0.440, 0.007);
		} else if (Kind == 7) { // compass card that turns under a fixed line, with a needle to the target
			float2 Q = float2(cos(Course) * M.x - sin(Course) * M.y, sin(Course) * M.x + cos(Course) * M.y);
			Col += W * (Mark(Q, 0.0, Turn, 12, 0.36, 0.44, 0.009) + 0.6 * Mark(Q, 0.0, Turn, 72, 0.405, 0.44, 0.005));
			for (int I = 0; I < 12; ++I) { float Z = float(I) * 0.5236 - Course; float2 At = float2(sin(Z), -cos(Z)) * 0.295; Col += W * Number(M, At - float2(I * 3 > 9 ? 0.050 : 0.024, 0.0), 0.075, float(I * 3), I * 3 > 9 ? 2 : 1); }
			for (int I = 0; I < 8; ++I) if (Contact[I].z > 2.5 && Contact[I].z < 3.5) Col = lerp(Col, G, Hand(M, atan2(Contact[I].x, Contact[I].y), 0.24, 0.014));
			Col = lerp(Col, A, max(Bar(M, float2(0.0, -0.10), float2(0.0, 0.10), 0.014), max(Bar(M, float2(-0.08, -0.01), float2(0.08, -0.01), 0.012), smoothstep(0.030, 0.018, length(M - float2(0.0, -0.465))))));
		} else if (Kind == 8) { Col = Dial(M, Gauge[0].w / 2500.0, 5, 5, 5, -2.4, 4.8, 0); // hundreds of km/h
		} else if (Kind == 9) { // altitude: hundreds of metres on the scale, a short hand for thousands, a counter
			Col = Dial(M, frac(Gauge[1].x / 1000.0), 10, 5, 1, 0.0, Turn, 0);
			Col = lerp(Col, float3(0.01, 0.01, 0.01), Block(P, float2(0.5, 0.67), float2(0.155, 0.055))) + W * Number(P, float2(0.365, 0.67), 0.075, Gauge[1].x, 5);
			Col = lerp(Col, W, Hand(M, frac(Gauge[1].x / 10000.0) * Turn, 0.21, 0.024));
		} else if (Kind == 10) { // climb: zero on the left
			Col += W * (Mark(M, -4.2708, 5.4, 6, 0.375, 0.465, 0.009) + 0.7 * Mark(M, -4.2708, 5.4, 30, 0.425, 0.465, 0.005));
			for (int I = -3; I <= 3; ++I) { float Z = -1.5708 + 0.9 * float(I); Col += W * Number(M, float2(sin(Z), -cos(Z)) * 0.300 - float2(0.026, 0.0), 0.085, float(I), 1); }
			Col = lerp(Col, W * 1.15, Hand(M, -1.5708 + clamp(Rise / 300.0, -1.0, 1.0) * 2.7, 0.36, 0.016));
		} else if (Kind == 11) { Col = Dial(M, Rpm / 1.1, 11, 2, 1, -2.4, 4.8, 0); Col = lerp(Col, A, Hand(M, -2.4 + 4.8 * (Rpm / 1.1 - 0.012 + 0.003 * sin(Time * 3.0)), 0.33, 0.009)); Col += R * 0.8 * step(abs(L - 0.478), 0.012) * step(1.8, atan2(M.x, -M.y)) * step(atan2(M.x, -M.y), 2.4);
		} else if (Kind == 12) { Col = Dial(M, 0.42 + 0.40 * Gauge[1].y, 5, 4, 2, -2.4, 4.8, 0); Col += R * 0.8 * step(abs(L - 0.478), 0.012) * step(1.7, atan2(M.x, -M.y)) * step(atan2(M.x, -M.y), 2.4);
		} else if (Kind == 13) { Col = Dial(M, 0.52 + 0.10 * Gauge[1].y + 0.004 * sin(Time * 2.3 + P.x), 4, 5, 1, -2.2, 4.4, 0); Col += G * 0.7 * step(abs(L - 0.478), 0.012) * step(abs(atan2(M.x, -M.y) - 0.3), 0.7);
		} else if (Kind == 14) { Col = Dial(M, (Gauge[3].z + 1.0) / 11.0, 11, 2, 1, -2.4, 4.8, -1); // load in g
		} else if (Kind == 15) { // western radar warner: who is near, on a green tube
			Col = float3(0.002, 0.012, 0.006) + G * (0.35 * Ring(M, 0.20, 0.008) + 0.35 * Ring(M, 0.44, 0.008) + 0.5 * Mark(M, 0.0, Turn, 12, 0.40, 0.44, 0.008) + 0.4 * (Bar(M, float2(-0.04, 0.0), float2(0.04, 0.0), 0.007) + Bar(M, float2(0.0, -0.04), float2(0.0, 0.04), 0.007)));
			for (int I = 0; I < 8; ++I) { float4 T = Contact[I]; if (T.z < 0.5 || (T.z > 1.5 && T.z < 2.5)) continue; float2 D = M - normalize(T.xy + 0.0001) * float2(1.0, -1.0) * clamp(length(T.xy) * 0.55 + 0.06, 0.08, 0.40); Col += G * (T.z > 3.5 ? step(0.4, frac(Time * 4.0)) * (Letter(D / 0.10 + 0.5, 22) + Ring(D, 0.075, 0.010)) : Letter(D / 0.10 + 0.5, 11 + I)); }
		} else if (Kind == 16) { // eastern radar warner: the outline of the aircraft, and a lamp in each direction
			float2 Q = float2(abs(M.x), M.y); float Shape = max(Bar(Q, float2(0.0, -0.22), float2(0.0, 0.18), 0.030), max(Bar(Q, float2(0.0, -0.02), float2(0.17, 0.08), 0.022), Bar(Q, float2(0.0, 0.16), float2(0.08, 0.20), 0.018)));
			Col += W * 0.28 * Shape;
			for (int I = 0; I < 10; ++I) { float Z = (float(I) + 0.5) * 0.62832; float2 D = M - float2(sin(Z), -cos(Z)) * 0.37; float On = 0.0; for (int J = 0; J < 8; ++J) if (Contact[J].z > 0.5 && !(Contact[J].z > 1.5 && Contact[J].z < 2.5) && cos(atan2(Contact[J].x, Contact[J].y) - Z) > 0.95) On = max(On, Contact[J].z > 3.5 ? 2.0 : 1.0); float Spot = smoothstep(0.042, 0.032, length(D)); Col = lerp(Col, On > 1.5 ? R * 1.4 * step(0.4, frac(Time * 5.0)) : (On > 0.5 ? A * 1.2 : A * 0.05), Spot); }
			for (int I = 0; I < 6; ++I) Col += (float(I) < 6.0 * Gauge[3].x ? R : G * 0.10) * Block(P, float2(0.20 + 0.12 * float(I), 0.955), float2(0.045, 0.018));
		} else if (Kind == 17) { // engine tapes: speed, heat and flow for two engines
			float2 Q = float2(P.x * 3.0, P.y); int I = int(floor(Q.x)); float X = frac(Q.x), V = I == 0 ? Rpm : (I == 1 ? 0.42 + 0.40 * Gauge[1].y : 0.12 + 0.75 * Gauge[1].y * Gauge[1].y), Y = (0.92 - Q.y) / 0.78;
			Col += W * (0.8 * step(abs(X - 0.5), 0.05 + 0.05 * step(frac(Y * 5.0 + 0.02), 0.04)) * step(frac(Y * 10.0 + 0.04), 0.08) * step(0.0, Y) * step(Y, 1.01));
			float Pair = max(step(abs(X - 0.30), 0.07), step(abs(X - 0.70), 0.07)) * step(0.0, Y) * step(Y, 1.0); Col += Pair * (Y < V ? W * 0.85 : float3(0.03, 0.03, 0.03));
			Col += C * 0.6 * Words(float2(X, P.y * 3.0), float2(0.16, 0.20), 0.24, I == 0 ? int4(27, 25, 22, -1) : (I == 1 ? int4(14, 16, 29, -1) : int4(15, 15, -1, -1)));
		} else if (Kind == 18) { // captions that light up when something is wrong
			float2 Q = P * float2(2.0, 6.0); int I = int(floor(Q.x)) + 2 * int(floor(Q.y)); float2 F = frac(Q);
			float On = I == 0 ? step(Gauge[1].w, 0.25) : (I == 1 ? Gauge[3].x : (I == 2 ? step(Gauge[1].w, 0.5) : (I == 3 ? step(0.02, Gauge[3].y) : (I == 4 ? step(0.02, Gauge[1].z) * step(Gauge[1].z, 0.98) : (I == 5 ? step(Gauge[1].w, 0.75) : (I == 6 ? step(Gauge[2].z, 0.5) : (I == 7 ? step(Gauge[2].x, 0.5) : 0.0)))))));
			int4 T = I == 0 ? int4(15, 18, 27, 14) : (I == 1 ? int4(22, 28, 21, -1) : (I == 2 ? int4(17, 34, 13, -1) : (I == 3 ? int4(11, 10, 34, -1) : (I == 4 ? int4(16, 14, 10, 27) : (I == 5 ? int4(14, 21, 14, 12) : (I == 6 ? int4(15, 21, 27, -1) : (I == 7 ? int4(16, 30, 23, -1) : (I == 8 ? int4(15, 30, 14, 21) : (I == 9 ? int4(24, 18, 21, -1) : (I == 10 ? int4(16, 14, 23, -1) : int4(24, 33, 34, -1)))))))))));
			float3 K = I < 2 ? R : A; float In = Block(F, float2(0.5, 0.5), float2(0.46, 0.42));
			Col = In * (K * On * 0.55 + float3(0.012, 0.013, 0.014)) + (On > 0.5 ? float3(0.0, 0.0, 0.0) - K * 0.5 : W * 0.16) * Words(F * float2(2.4, 1.0), float2(0.42, 0.5), 0.52, T);
		} else if (Kind == 19) { // clock
			Col = Dial(M, 0.0, 12, 5, 1, 0.0, Turn, 0); Col = lerp(Col, W, max(Hand(M, Time / 3600.0 * Turn + 2.1, 0.33, 0.012), Hand(M, Time / 43200.0 * Turn + 4.4, 0.21, 0.018))); Col = lerp(Col, A, Hand(M, floor(Time) / 60.0 * Turn, 0.36, 0.006));
		} else if (Kind == 20) { // a green tube that repeats the head-up display
			float Co = cos(Gauge[0].y), Si = sin(Gauge[0].y); float2 Q = float2(Co * M.x + Si * M.y, -Si * M.x + Co * M.y); Q.y -= clamp(Gauge[0].x * 0.6, -0.30, 0.30);
			float On = Bar(float2(abs(Q.x), Q.y), float2(0.09, 0.0), float2(0.30, 0.0), 0.007) + Ring(M, 0.035, 0.007) + Bar(float2(abs(M.x), M.y), float2(0.035, 0.0), float2(0.085, 0.0), 0.007) + Number(P, float2(0.06, 0.13), 0.085, Gauge[0].w, 4) + Number(P, float2(0.66, 0.13), 0.085, Gauge[1].x, 5) + Number(P, float2(0.42, 0.07), 0.065, Degrees, 3);
			for (int I = 0; I < 8; ++I) { float4 T = Contact[I]; if (T.z < 0.5 || T.y < 0.05 || (T.z > 1.5 && T.z < 2.5)) continue; float2 D = M - float2(clamp(T.x / max(T.y, 0.05) * 0.4, -0.42, 0.42), 0.36 - 0.55 * length(T.xy)); On += Outline(D, float2(0.0, 0.0), float2(0.022, 0.022), 0.007); }
			Col = float3(0.004, 0.022, 0.010) + G * min(On, 1.0) + G * 0.02 * step(0.5, frac(P.y * 60.0));
		} else if (Kind == 21) { // a wide display: the picture of the sky on two thirds of it, flight and engines beside that
			float2 Q = float2((P.x - 0.33) / 0.62, P.y - 0.5) * float2(1.30 * 0.62, 1.0); Col = float3(0.010, 0.028, 0.040);
			if (P.x < 0.66) {
				float2 Land = Q * 3.0 + float2(sin(Course), -cos(Course)) * 0.7; Col += float3(0.03, 0.05, 0.035) * smoothstep(0.1, 0.2, sin(Land.x * 2.3 + 1.7 * sin(Land.y * 1.9)) * 0.5 + 0.3 * sin(Land.y * 4.1));
				Q.y -= 0.12; for (int I = 1; I < 4; ++I) Col += C * 0.25 * Ring(Q, 0.15 * float(I), 0.004);
				Col += C * 0.22 * Bar(float2(abs(Q.x), Q.y), float2(0.0, 0.0), float2(0.34, -0.42), 0.004) + C * 0.45 * Mark(Q, -Course, Turn, 12, 0.435, 0.465, 0.005);
				Col += W * max(Bar(Q, float2(0.0, -0.028), float2(0.0, 0.026), 0.007), Bar(Q, float2(-0.024, 0.006), float2(0.024, 0.006), 0.007));
				for (int I = 0; I < 8; ++I) { float4 T = Contact[I]; if (T.z < 0.5) continue; float2 D = Q - T.xy * float2(0.46, -0.46), Way = float2(sin(T.w), -cos(T.w)); float3 K = T.z > 3.5 ? A : (T.z > 1.5 && T.z < 2.5 ? G : R); Col += K * (smoothstep(0.017, 0.010, abs(D.x) + abs(D.y)) + Bar(D, float2(0.0, 0.0), Way * 0.045, 0.004)) + W * Outline(D, float2(0.0, 0.0), float2(0.032, 0.032), 0.005) * step(2.5, T.z) * step(T.z, 3.5); }
				Col += W * Number(P, float2(0.29, 0.06), 0.055, Degrees, 3);
			} else {
				float2 S = float2((P.x - 0.66) / 0.34, P.y); Col = float3(0.006, 0.012, 0.016);
				if (S.y < 0.42) { float2 B = float2(S.x - 0.5, (S.y - 0.21) * 1.0); Col = Horizon(B * float2(1.0, 1.0), 2.2) * 0.8; Col = lerp(Col, A, max(Bar(float2(abs(B.x), B.y), float2(0.08, 0.0), float2(0.24, 0.0), 0.012), smoothstep(0.02, 0.01, length(B)))); }
				else for (int I = 0; I < 2; ++I) { float X = 0.28 + 0.44 * float(I), Y = (0.90 - S.y) / 0.36; Col += step(abs(S.x - X), 0.07) * step(0.0, Y) * step(Y, 1.0) * (Y < Rpm ? (Y > 0.94 ? A : G) * 0.7 : float3(0.02, 0.03, 0.03)); Col += W * Number(float2(S.x, S.y * 2.2), float2(X - 0.13, 0.48 * 2.2), 0.12, Rpm * 100.0, 3); }
				Col += C * 0.5 * (step(S.x, 0.012) + step(abs(S.y - 0.425), 0.004));
			}
		} else if (Kind == 22) { // lines of green text: heading and altitude, speed and load, weapons
			float2 Q = P * float2(2.6, 1.0);
			Col = float3(0.004, 0.014, 0.008) + G * (Words(Q, float2(0.10, 0.18), 0.21, int4(17, 13, 16, -1)) + Number(Q, float2(0.72, 0.18), 0.21, Degrees, 3) + Words(Q, float2(1.42, 0.18), 0.21, int4(10, 21, 29, -1)) + Number(Q, float2(1.98, 0.18), 0.21, Gauge[1].x / 100.0, 3)
				+ Words(Q, float2(0.10, 0.50), 0.21, int4(28, 25, 13, -1)) + Number(Q, float2(0.72, 0.50), 0.21, Gauge[0].w, 4) + Words(Q, float2(1.62, 0.50), 0.21, int4(16, -1, -1, -1)) + Number(Q, float2(1.98, 0.50), 0.21, max(Gauge[3].z, 0.0), 1)
				+ Words(Q, float2(0.10, 0.82), 0.21, int4(22, 28, 21, -1)) + Number(Q, float2(0.72, 0.82), 0.21, Gauge[2].x, 2) + Words(Q, float2(1.42, 0.82), 0.21, int4(15, 21, 27, -1)) + Number(Q, float2(1.98, 0.82), 0.21, Gauge[2].z, 2));
		} else { // the big round tube of a radar officer
			float2 Q = M - float2(0.0, 0.20); float Beam = abs(atan2(Q.x, -Q.y) - 1.05 * sin(Time * 1.3));
			Col = float3(0.004, 0.026, 0.014) + G * (0.28 * step(length(Q), 0.62) * smoothstep(0.10, 0.0, Beam) + 0.4 * Bar(float2(abs(Q.x), Q.y), float2(0.0, 0.0), float2(0.40, -0.23), 0.005) + 0.3 * (Ring(Q, 0.22, 0.005) + Ring(Q, 0.44, 0.005)) * step(Q.y, -abs(Q.x) * 0.57));
			Col += G * max(Bar(Q, float2(0.0, -0.02), float2(0.0, 0.02), 0.007), Bar(Q, float2(-0.02, 0.0), float2(0.02, 0.0), 0.007));
			for (int I = 0; I < 8; ++I) { float4 T = Contact[I]; if (T.z < 0.5) continue; float2 D = Q - T.xy * float2(0.62, -0.62), Way = float2(sin(T.w), -cos(T.w)); bool Friend = T.z > 1.5 && T.z < 2.5; Col += G * 1.3 * ((Friend ? Ring(D, 0.022, 0.006) * step(D.y, 0.0) : Bar(float2(abs(D.x), D.y), float2(0.0, -0.022), float2(0.022, 0.0), 0.006)) + smoothstep(0.010, 0.005, length(D)) + Bar(D, float2(0.0, 0.0), Way * 0.06, 0.004)) + G * Ring(D, 0.040, 0.006) * step(2.5, T.z) * step(T.z, 3.5); }
			Col += G * 0.8 * (Number(M, float2(-0.05, -0.43), 0.055, Degrees, 3) + Number(M, float2(-0.08, 0.42), 0.055, Gauge[1].x, 5));
		}
		return Col;
	}
	float3 Show(float2 P, int Kind) {
		if (Kind > 5) return Special(P, Kind) * 0.85;
		const float3 G = float3(0.20, 0.95, 0.48), C = float3(0.28, 0.78, 0.98), A = float3(1.0, 0.66, 0.18), R = float3(1.0, 0.18, 0.12), W = float3(0.80, 0.88, 0.90);
		float3 Col = float3(0.004, 0.010, 0.013); float2 M = P - 0.5;
		if (Kind == 0) { // the air around
			float2 Q = P - float2(0.5, 0.62);
			for (int I = 1; I < 4; ++I) Col += C * 0.22 * Ring(Q, 0.18 * float(I), 0.006);
			float H = Gauge[0].z;
			for (int I = 0; I < 12; ++I) { float Aa = float(I) * 0.5236 - H; float2 D = float2(sin(Aa), -cos(Aa)); Col += C * 0.5 * Bar(Q, D * 0.50, D * 0.54, 0.006); }
			float Sweep = frac((atan2(Q.x, -Q.y) - Time * 2.2) / 6.2832);
			Col += G * 0.16 * pow(Sweep, 6.0) * step(length(Q), 0.54);
			Col += W * (Bar(Q, float2(0.0, -0.030), float2(0.0, 0.030), 0.006) + Bar(Q, float2(-0.026, 0.008), float2(0.026, 0.008), 0.006));
			for (int I = 0; I < 8; ++I) {
				float4 T = Contact[I]; if (T.z < 0.5) continue;
				float2 D = Q - T.xy * float2(0.54, -0.54); float3 K = T.z > 3.5 ? A : (T.z > 1.5 && T.z < 2.5 ? G : R);
				float2 Way = float2(sin(T.w), -cos(T.w));
				Col += K * (smoothstep(0.018, 0.010, abs(D.x) + abs(D.y)) + Bar(D, float2(0.0, 0.0), Way * 0.045, 0.004));
				if (T.z > 2.5 && T.z < 3.5) Col += W * Outline(D, float2(0.0, 0.0), float2(0.036, 0.036), 0.006) * step(0.3, frac(Time * 2.0));
			}
			Col += G * Number(P, float2(0.43, 0.055), 0.065, fmod(Gauge[0].z * 57.29578 + 360.0, 360.0), 3) + W * 0.6 * Words(P, float2(0.03, 0.055), 0.05, int4(27, 13, 27, -1)) + A * Gauge[3].x * step(0.5, frac(Time * 4.0)) * Outline(P, float2(0.5, 0.5), float2(0.485, 0.485), 0.02);
		} else if (Kind == 1 || Kind == 5) {
			Col = Horizon(M, 1.5) * 0.9;
			Col += A * (Bar(M, float2(-0.17, 0.0), float2(-0.06, 0.0), 0.012) + Bar(M, float2(0.06, 0.0), float2(0.17, 0.0), 0.012) + smoothstep(0.016, 0.008, length(M)));
			Col += W * Ring(M, 0.40, 0.006) * step(M.y, -0.20);
			float2 D = float2(sin(-Gauge[0].y), -cos(Gauge[0].y)); Col += A * smoothstep(0.020, 0.012, length(M - D * 0.37));
			if (Kind == 1) {
				Col *= 1.0 - 0.8 * max(Block(P, float2(0.13, 0.5), float2(0.115, 0.06)), Block(P, float2(0.86, 0.5), float2(0.13, 0.06)));
				Col += G * (Number(P, float2(0.03, 0.5), 0.075, Gauge[0].w, 4) + Number(P, float2(0.745, 0.5), 0.075, Gauge[1].x, 5) + Outline(P, float2(0.13, 0.5), float2(0.115, 0.06), 0.006) + Outline(P, float2(0.86, 0.5), float2(0.13, 0.06), 0.006) + Number(P, float2(0.43, 0.92), 0.075, fmod(Gauge[0].z * 57.29578 + 360.0, 360.0), 3));
			} else Col *= smoothstep(0.50, 0.47, length(M));
		} else if (Kind == 2) { // engines and airframe
			float Rpm = 0.72 + 0.28 * Gauge[1].y;
			for (int I = 0; I < 2; ++I) {
				float2 Q = P - float2(0.27 + 0.46 * float(I), 0.30); float Aa = atan2(Q.x, -Q.y), T = (Aa + 2.4) / 4.8, L = length(Q), Want = clamp(Rpm + 0.004 * sin(Time * 7.0 + float(I) * 2.0), 0.0, 1.0);
				Col += (T > 0.86 ? A : G) * step(0.0, T) * step(T, 1.0) * (step(T, Want) * 0.75 + 0.12) * step(0.125, L) * step(L, 0.165);
				Col += W * Number(P, float2(0.205 + 0.46 * float(I), 0.30), 0.075, Want * 100.0, 3) + C * 0.7 * Words(P, float2(0.215 + 0.46 * float(I), 0.42), 0.055, int4(27, 25, 22, -1));
			}
			Col += C * 0.7 * (Words(P, float2(0.05, 0.58), 0.065, int4(17, 30, 21, 21)) + Words(P, float2(0.05, 0.70), 0.065, int4(27, 25, 22, -1)) + Words(P, float2(0.05, 0.84), 0.065, int4(16, 14, 10, 27)));
			Col += (Gauge[1].w > 0.5 ? G : (Gauge[1].w > 0.25 ? A : R)) * Block(P, float2(0.28 + 0.33 * Gauge[1].w, 0.58), float2(0.33 * Gauge[1].w, 0.022)) * 0.8 + G * Block(P, float2(0.28 + 0.33 * Rpm, 0.70), float2(0.33 * Rpm, 0.022)) * 0.6;
			Col += W * 0.4 * (Outline(P, float2(0.61, 0.58), float2(0.335, 0.027), 0.005) + Outline(P, float2(0.61, 0.70), float2(0.335, 0.027), 0.005));
			for (int I = 0; I < 3; ++I) Col += (Gauge[1].z > 0.98 ? G : (Gauge[1].z > 0.01 ? A * step(0.5, frac(Time * 3.0)) : float3(0.05, 0.05, 0.05))) * Block(P, float2(0.38 + 0.16 * float(I), I == 1 ? 0.82 : 0.87), float2(0.05, 0.025)); // three greens
		} else if (Kind == 3) { // weapons
			float2 Q = float2(abs(M.x), P.y); float Body = min(Q.x - 0.05 * smoothstep(0.06, 0.30, Q.y), 0.9 - Q.y), WingLine = max(Q.x - (Q.y - 0.30) * 0.95, Q.y - 0.66);
			float Lines = smoothstep(0.010, 0.004, abs(Q.x - 0.05 * smoothstep(0.06, 0.30, Q.y))) * step(0.06, Q.y) * step(Q.y, 0.86) + Bar(Q, float2(0.05, 0.36), float2(0.38, 0.62), 0.007) + Bar(Q, float2(0.38, 0.62), float2(0.05, 0.68), 0.007) + Bar(Q, float2(0.05, 0.76), float2(0.17, 0.86), 0.007) + Bar(Q, float2(0.17, 0.86), float2(0.05, 0.86), 0.007);
			Col += C * 0.45 * min(Lines, 1.0);
			for (int I = 0; I < 2; ++I) { float S = float(I) * 2.0 - 1.0; Col += (Gauge[2].w > 0.5 ? A : G) * Block(P, float2(0.5 + S * 0.24, 0.56), float2(0.012, 0.075)) * step(float(I) + 0.5, Gauge[2].x) + G * Block(P, float2(0.5 + S * 0.13, 0.52), float2(0.014, 0.09)) * step(float(I) + 0.5, Gauge[2].y); }
			Col += G * (Number(P, float2(0.05, 0.10), 0.085, Gauge[2].x, 2) + Number(P, float2(0.80, 0.10), 0.085, Gauge[2].y, 2)) + W * Number(P, float2(0.80, 0.92), 0.075, Gauge[2].z, 2) + C * 0.7 * Words(P, float2(0.62, 0.92), 0.05, int4(15, 21, 27, -1));
			Col += Gauge[3].y > 0.05 ? A * Words(P, float2(0.05, 0.92), 0.06, int4(11, 10, 34, -1)) : G * 0.7 * Words(P, float2(0.05, 0.92), 0.06, int4(27, 13, 34, -1));
		} else { // the read-out over the keys
			float2 Q = P * float2(3.0, 1.0);
			Col += G * (Number(Q, float2(0.12, 0.5), 0.55, fmod(Gauge[0].z * 57.29578 + 360.0, 360.0), 3) + Number(Q, float2(1.55, 0.5), 0.55, Gauge[1].x * 0.1, 3)) + G * 0.6 * Bar(Q, float2(1.44, 0.2), float2(1.44, 0.8), 0.03);
		}
		return Col * (0.94 + 0.06 * step(0.5, frac(P.y * 120.0)));
	}
};
FSgDisplays Displays;
Displays.Time = Seconds;
Displays.Gauge[0] = float4(Gauge0, Gauge0W);
Displays.Gauge[1] = float4(Gauge1, Gauge1W);
Displays.Gauge[2] = float4(Gauge2, Gauge2W);
Displays.Gauge[3] = float4(Gauge3, Gauge3W);
Displays.Contact[0] = float4(Contact0, Contact0W);
Displays.Contact[1] = float4(Contact1, Contact1W);
Displays.Contact[2] = float4(Contact2, Contact2W);
Displays.Contact[3] = float4(Contact3, Contact3W);
Displays.Contact[4] = float4(Contact4, Contact4W);
Displays.Contact[5] = float4(Contact5, Contact5W);
Displays.Contact[6] = float4(Contact6, Contact6W);
Displays.Contact[7] = float4(Contact7, Contact7W);
'''
SCREEN_CODE = '''Shine = 0.0; // the colour of a display holds places, not light
	float2 Place = Paint.rg * Paint.rg, Right = ddx(Place), Down = ddy(Place);
	for (int Look = 0; Look < 4; ++Look) // four looks at each pixel keep the small letters readable
	{
		Shine += Displays.Show(Place + Right * (float(Look) * 0.25 - 0.375) + Down * (float((Look * 2) % 4 + Look / 2) * 0.25 - 0.375), (int)(Paint.b * Paint.b * 32.0 + 0.5));
	}
	Shine *= 0.25 * (1.5 - 0.9 * Night);
'''

# Canopies and head-up displays: a little tint, and more to see in them the flatter one looks.
GLASS_CODE = '''
float Edge = pow(1.0 - saturate(abs(dot(normalize(WorldNormal), ToEye))), 4.0);
OutRough = 0.04;
OutOpacity = 0.16 + 0.50 * Edge;
return Paint * Paint * 0.35;
'''

# Texture splatting: four materials, mixed by weights in the vertices. Each has two colours, a roughness
# and a style (sg::GroundStyle: sand, plants, rock, snow, salt), and its own close-up pattern in Patterns.
GROUND_CODE = '''
struct FSgGround
{
	float4 Pattern(Texture2D Tex, SamplerState TexSampler, float2 Flat, float2 Wall, float Cliff, float Size)
	{
		return lerp(Texture2DSample(Tex, TexSampler, Flat / Size), Texture2DSample(Tex, TexSampler, Wall * float2(0.55, 1.0) / Size), Cliff); // walls show their bedding
	}
};
FSgGround Ground;
float3 P = World * 0.01, N = normalize(WorldNormal);
float Dist = length(World - Eye) * 0.01, Cliff = smoothstep(0.80, 0.62, N.z), Run = (P.x - P.y) * 0.7;
float2 Wall = float2(Run, P.z);
float4 Weight = float4(Weights, Weight3);
float4 First[4], Second[4];
First[0] = float4(LayerA0, LayerA0W); First[1] = float4(LayerA1, LayerA1W); First[2] = float4(LayerA2, LayerA2W); First[3] = float4(LayerA3, LayerA3W);
Second[0] = float4(LayerB0, LayerB0W); Second[1] = float4(LayerB1, LayerB1W); Second[2] = float4(LayerB2, LayerB2W); Second[3] = float4(LayerB3, LayerB3W);

// What running water left behind: finer slopes than the far grids have, and gullies.
float2 Spot = (P.xy - ReliefBox.xy) * float2(ReliefBox.z, ReliefBoxW), Rim = min(Spot, 1.0 - Spot);
float Worn = smoothstep(0.0, 0.03, min(Rim.x, Rim.y));
float4 Marks = Texture2DSample(Relief, ReliefSampler, Spot);
float2 Slope = Marks.xy * 2.0 - 1.0;
N = normalize(lerp(N, float3(Slope, sqrt(max(1.0 - dot(Slope, Slope), 0.02))), Worn * smoothstep(2500.0, 7000.0, Dist)));
float Flow = smoothstep(0.35, 0.85, Marks.z) * Worn;

float4 Near = Ground.Pattern(Patterns, PatternsSampler, P.xy, Wall, Cliff, 17.0), Mid = Ground.Pattern(Patterns, PatternsSampler, P.xy, Wall, Cliff, 83.0), Far = Ground.Pattern(Patterns, PatternsSampler, P.yx, Wall, Cliff, 410.0);
float4 B = Texture2DSample(Noise, NoiseSampler, P.xy / 730.0), Big = Texture2DSample(Noise, NoiseSampler, P.yx / 5300.0);
float K0 = 1.0 - smoothstep(60.0, 500.0, Dist), K1 = 1.0 - smoothstep(400.0, 3500.0, Dist);
float4 Grain = 0.5 + (Near - 0.5) * 0.45 * K0 + (Mid - 0.5) * float4(0.45, 0.32, 0.8, 0.8) * K1 + (Far - 0.5) * float4(0.25, 0.4, 0.5, 0.4);

// Where two materials meet, the one that stands higher here shows.
float4 Tall = 0.0, Used = 0.0, Pick[4];
for (int I = 0; I < 4; ++I)
{
	float Style = Second[I].w;
	Pick[I] = Style < 0.5 ? float4(1.0, 0.0, 0.0, 0.0) : (Style < 1.5 ? float4(0.0, 1.0, 0.0, 0.0) : (Style < 2.5 ? float4(0.0, 0.0, 1.0, 0.0) : (Style < 3.5 ? float4(0.5, 0.0, 0.0, 0.0) : float4(0.0, 0.0, 0.0, 1.0))));
	Tall[I] = Weight[I] > 0.01 ? Weight[I] + (dot(Pick[I], Grain) - 0.5) * 0.55 * min(Weight[I] * 6.0, 1.0) : 0.0;
}
float Best = max(max(Tall.x, Tall.y), max(Tall.z, Tall.w)), Rough = 0.0, All = 0.0, Rock = 0.0, Salt = 0.0;
float3 Base = 0.0;
for (int J = 0; J < 4; ++J)
{
	float W = Weight[J] > 0.01 ? max(Tall[J] - Best + 0.24, 0.0) : 0.0, Style = Second[J].w;
	float G = Style > 2.5 && Style < 3.5 ? 0.5 + (Grain.r - 0.5) * 0.25 : dot(Pick[J], Grain);
	Base += W * lerp(First[J].rgb, Second[J].rgb, saturate(B.r * 0.7 + Big.g * 0.6 - 0.15)) * (Style > 3.5 ? 1.0 : 0.45 + 1.1 * G);
	Rough += W * First[J].w;
	Used += W * Pick[J];
	All += W;
	Rock += Style > 1.5 && Style < 2.5 ? W : 0.0;
	Salt += Style > 3.5 ? W : 0.0;
}
All = max(All, 0.0001);
Base /= All; Rough /= All; Used /= All; Rock /= All; Salt /= All;
Base *= 0.80 + 0.40 * B.g;

// Farmland on low, level ground: crops in rows, bare earth, hedges between the fields.
float Farm = Used.g * smoothstep(0.970, 0.990, N.z) * smoothstep(Shore + 3.0, Shore + 8.0, P.z) * (1.0 - smoothstep(110.0, 190.0, P.z)) * smoothstep(0.44, 0.52, Big.r + (B.g - 0.5) * 0.25);
if (Farm > 0.01)
{
	float2 T = float2(P.x * 0.913 + P.y * 0.407, P.y * 0.913 - P.x * 0.407);
	float Row = floor(T.y / 170.0);
	T.x += 310.0 * frac(sin(Row * 78.233) * 437.585);
	float2 Field = float2(floor(T.x / 250.0), Row), Side = (0.5 - abs(frac(T / float2(250.0, 170.0)) - 0.5)) * float2(250.0, 170.0);
	float H = frac(sin(dot(Field, float2(12.9898, 78.233))) * 43758.5453), Edge = min(Side.x, Side.y);
	float3 Crop = H < 0.45 ? lerp(float3(0.055, 0.105, 0.026), float3(0.115, 0.165, 0.050), H * 2.2) : (H < 0.75 ? lerp(float3(0.36, 0.27, 0.10), float3(0.25, 0.21, 0.09), (H - 0.45) * 3.3) : float3(0.155, 0.100, 0.062));
	Crop *= (0.80 + 0.40 * Mid.g) * (1.0 + 0.22 * sin((H * 7.0 - floor(H * 7.0) > 0.5 ? T.x : T.y) * 1.9) * K0);
	Crop = lerp(Crop, float3(0.030, 0.055, 0.018) * (0.7 + 0.6 * Near.g), 1.0 - smoothstep(2.5, 5.0, Edge + (Near.r - 0.5) * 3.0));
	Base = lerp(Base, Crop, Farm * 0.88);
}
// Close to the ground its grain shows.
float4 Dust = Texture2DSample(Patterns, PatternsSampler, P.xy / 3.1);
Base *= 1.0 + (dot(Used, Dust) - 0.5) * 0.55 * (1.0 - smoothstep(20.0, 160.0, Dist)) * (1.0 - Salt * 0.6);

// Photographs of sand and rock: slopes in RG, roughness in B, brightness in A, all about 0.5.
float Tight = 1.0 - smoothstep(25.0, 150.0, Dist), Loose = 1.0 - smoothstep(180.0, 1500.0, Dist);
float4 SandNear = (Texture2DSample(SandPhoto, SandPhotoSampler, P.xy / 3.7) - 0.5) * Tight * Used.r, SandFar = (Texture2DSample(SandPhoto, SandPhotoSampler, P.yx / 29.0 + 0.3) - 0.5) * Loose * Used.r;
float4 RockNear = (Ground.Pattern(RockPhoto, RockPhotoSampler, P.xy, Wall, Cliff, 6.5) - 0.5) * Tight * Used.b, RockFar = (Ground.Pattern(RockPhoto, RockPhotoSampler, P.xy + 9.0, Wall + 9.0, Cliff, 47.0) - 0.5) * Loose * Used.b;
Base *= max(1.0 + 2.2 * (SandNear.a + 0.7 * SandFar.a) + 1.3 * (RockNear.a + 0.8 * RockFar.a), 0.2);
Rough = clamp(Rough + 0.7 * (SandNear.b + SandFar.b * 0.5 + RockNear.b + RockFar.b * 0.5), 0.2, 1.0);
float2 Fine = SandNear.rg + 0.7 * SandFar.gr + RockNear.rg * 1.2 + RockFar.rg;

// Bedding planes bend gently; warm rock shows them most.
float Warm = clamp((Base.r - Base.b) * 4.0, 0.15, 1.0), Bed = P.z + (Texture2DSample(Noise, NoiseSampler, P.xy / 3100.0).g - 0.5) * 160.0 + (B.r - 0.5) * 22.0;
float Strata = Texture2DSample(Noise, NoiseSampler, float2(0.31, Bed / 420.0)).r * 0.6 + Texture2DSample(Noise, NoiseSampler, float2(0.77 + Run / 90000.0, Bed / 130.0)).r * 0.4;
Base *= lerp(1.0, 0.66 + 0.68 * Strata, Rock * Warm * smoothstep(0.985, 0.90, N.z));
Base *= 1.0 - 0.28 * Flow * (1.0 - Salt); // damp beds of streams

// Bumps follow the surface: along the ground, or along and up a wall.
float2 AlongX = float2(1.2, 0.0), AlongY = float2(0.0, 1.2);
float BumpX = dot(Used, Ground.Pattern(Patterns, PatternsSampler, P.xy + AlongX, Wall + AlongX, Cliff, 83.0) - Mid), BumpY = dot(Used, Ground.Pattern(Patterns, PatternsSampler, P.xy + AlongY, Wall + AlongY, Cliff, 83.0) - Mid);
float3 Sideways = normalize(lerp(float3(1.0, 0.0, 0.0), float3(0.7, -0.7, 0.0), Cliff)), Upwards = lerp(float3(0.0, 1.0, 0.0), float3(0.0, 0.0, 1.0), Cliff);
N = normalize(N - (Sideways * BumpX + Upwards * BumpY) * (1.9 - 1.1 * Used.r - 1.45 * Used.g - 1.6 * Salt) * K1);
N = normalize(N + (Sideways * Fine.x + Upwards * Fine.y) * 1.3 * (1.0 - Farm * 0.8));

// Salt pans: plates with raised edges, and brine that mirrors the sky.
float Ridge = smoothstep(0.55, 0.75, Mid.a), Brine = smoothstep(0.38, 0.60, Big.g + (B.r - 0.5) * 0.35) * (1.0 - 0.8 * Ridge * K1);
Base *= lerp(1.0, (0.52 + 0.16 * B.g) * (1.0 + 0.35 * Ridge * K1) * lerp(1.0, 0.36, Brine), Salt);
Rough = lerp(Rough, lerp(0.62, 0.10, Brine), Salt);
float Wet = smoothstep(Shore + 1.8, Shore - 1.0, P.z); // wet sand, then the bed of the sea
Base = lerp(Base, float3(0.035, 0.085, 0.076), Wet * (0.35 + 0.55 * smoothstep(Shore, Shore - 6.0, P.z)));

// Standing brine mirrors far more light than a dielectric may, so part of it counts as metal of the same colour.
float Mirror = 0.7 * Brine * Salt;
OutMetal = Mirror;
OutRough = max(lerp(Rough, 0.35, Wet), 0.06);
OutNormal = N;
return saturate(Base / (1.0 - Mirror));
'''

WATER_CODE = '''
struct FSgWaves
{
	// Slopes of one layer. Each is turned by another angle, so the tiles never line up.
	float2 Layer(Texture2D Tex, SamplerState TexSampler, float2 P, float Size, float Turn, float2 Drift, float T)
	{
		float C = cos(Turn), S = sin(Turn);
		float2 Slope = Texture2DSample(Tex, TexSampler, float2(C * P.x - S * P.y, S * P.x + C * P.y) / Size + Drift * T / Size).rg - 0.5;
		return float2(C * Slope.x - S * Slope.y, S * Slope.x + C * Slope.y);
	}
};
FSgWaves Waves;
float2 P = World.xy * 0.01;
float Dist = length(World - Eye) * 0.01, Chop = 0.55 + 1.2 * Storm, Wide = Dist / (Dist + 1900.0);

// Pairs of unequal sizes: their sum repeats only after many kilometres.
float2 A = (Waves.Layer(Noise, NoiseSampler, P, 37.0, 0.4, float2(1.0, 0.7), Seconds) + Waves.Layer(Noise, NoiseSampler, P, 58.7, 2.2, float2(-0.6, 1.1), Seconds)) * 0.7;
float2 B = (Waves.Layer(Noise, NoiseSampler, P, 131.0, 1.7, float2(-1.7, 1.2), Seconds) + Waves.Layer(Noise, NoiseSampler, P, 211.3, 3.6, float2(1.3, 1.9), Seconds)) * 0.7;
float2 C = Waves.Layer(Noise, NoiseSampler, P, 577.0, 2.9, float2(2.0, -1.0), Seconds);
float2 G = Waves.Layer(Noise, NoiseSampler, P, 6100.0, 5.1, float2(3.0, 2.0), Seconds), E = Waves.Layer(Noise, NoiseSampler, P, 9700.0, 0.9, float2(-2.0, 3.0), Seconds);
float Lanes = clamp(0.5 + (G.x + E.y) * 1.6, 0.0, 1.0); // streaks of wind

float Crest = smoothstep(0.80 - 0.20 * Storm, 1.0, Texture2DSample(Noise, NoiseSampler, P / 53.0 + A * 0.3).r) * smoothstep(0.35, 0.8, Lanes + 0.4 * Storm) * (1.0 - Wide);
float Foam = saturate(Crest * (0.45 + 0.6 * Storm));
OutNormal = normalize(float3((A * 0.46 * exp(-Dist / 520.0) + B * 0.42 * exp(-Dist / 1500.0) + C * 0.20 * exp(-Dist / 2600.0)) * Chop, 1.0));
OutRough = lerp(lerp(0.10, 0.30, Wide), 0.8, Foam);
// Clear water has hardly a surface colour: what is seen is light that comes back out of the deep.
OutShine = Water * (0.75 + 0.55 * Lanes) * (0.35 + 0.9 * SunPower) * (1.0 - Foam);
return lerp(0.004, float3(0.62, 0.66, 0.66), Foam);
'''

SKY_DOME_CODE = SKY_CODE + '''
float3 D = -normalize(ToEye), C = Sky.Look(SkyMap, SkyMapSampler, D);
if (Outdoors < 0.5)
{
	return Fog;
}
float S = dot(D, SunDir);
C += Sun * (smoothstep(0.99990, 0.99996, S) * 30.0 + smoothstep(0.9990, 1.0, S) * 0.8) * Clear * SunPower;
if (Night > 0.01 && D.z > 0.0) // stars
{
	float3 G = D * 190.0, Cell = floor(G);
	float H = frac(sin(dot(Cell, float3(12.99, 78.23, 37.72))) * 43758.55);
	C += float3(0.85, 0.92, 1.0) * step(0.9965, H) * smoothstep(0.55, 0.0, length(frac(G) - 0.5)) * Night * smoothstep(0.02, 0.3, D.z) * Clear * 1.6;
}
// High ice cloud
float2 Q = D.xy / (max(D.z, 0.0) + 0.10);
float Ice = Texture2DSampleLevel(Noise, NoiseSampler, Q * float2(0.045, 0.16) + Seconds * 0.0006, 0.0).g * 0.7 + Texture2DSampleLevel(Noise, NoiseSampler, Q * float2(0.13, 0.31), 0.0).r * 0.4;
return lerp(C, lerp(Horizon, Sun, 0.5) * (0.35 + 0.8 * SunPower), smoothstep(0.52, 0.95, Ice) * 0.42 * smoothstep(0.015, 0.22, D.z) * (1.0 - Storm));
'''

# The deck is a flat sheet that the vertex shader lifts into waves.
CLOUD_LIFT_CODE = '''
float2 W = World.xy * 0.01;
float H = Texture2DSampleLevel(Noise, NoiseSampler, W / 9100.0 + Seconds * 0.0004, 0.0).g * 0.65 + Texture2DSampleLevel(Noise, NoiseSampler, W / 2600.0, 0.0).r * 0.35;
return float3(0.0, 0.0, (H - 0.5) * Swell * 100.0);
'''

CLOUD_CODE = '''
struct FSgDeck
{
	float Height(Texture2D Tex, SamplerState TexSampler, float2 W, float T)
	{
		float B = 1.0 - abs(Texture2DSample(Tex, TexSampler, W.yx / 1330.0).g * 2.0 - 1.0);
		return Texture2DSample(Tex, TexSampler, W / 9100.0 + T * 0.0004).g * 0.65 + Texture2DSample(Tex, TexSampler, W / 2600.0).r * 0.35 + (B * B - 0.4) * 0.13 + (Texture2DSample(Tex, TexSampler, W / 470.0).r - 0.5) * 0.09;
	}
};
FSgDeck Deck;
float2 W = World.xy * 0.01;
float Dist = length(World - Eye) * 0.01, E = 60.0 + Dist * 0.01;
float H = Deck.Height(Noise, NoiseSampler, W, Seconds);
float Dx = Deck.Height(Noise, NoiseSampler, W + float2(E, 0.0), Seconds) - H, Dy = Deck.Height(Noise, NoiseSampler, W + float2(0.0, E), Seconds) - H;
float3 N = normalize(float3(-float2(Dx, Dy) * Swell / E, 1.0)), C;
if (Below > 0.5)
{
	float K = smoothstep(0.30, 0.75, H);
	C = lerp(Zenith * 0.75, Horizon * 0.95, K) * (0.65 + 0.45 * SunPower) + Sun * SunPower * 0.08 + float3(0.6, 0.7, 0.95) * Lightning * (0.4 + 0.9 * Texture2DSample(Noise, NoiseSampler, W / 5200.0 + 0.3).b);
}
else
{
	float Light = clamp(dot(N, SunDir) * 0.95 + 0.22, 0.0, 1.0), Open = smoothstep(0.18, 0.72, H); // hollows stay blue
	C = lerp(Zenith, Horizon, 0.40 + 0.3 * Open) * (0.40 + 0.30 * Open) + Sun * SunPower * Light * lerp(0.44, 0.76, Open);
}
// Soft where it meets a mountain, and open around the camera on the way through.
OutOpacity = clamp((Behind - Here) * 0.01 / (90.0 + Here * 0.0002), 0.0, 1.0) * smoothstep(20.0, 260.0, Dist) * smoothstep(0.0, 0.12, H - (1.0 - Cover) * 1.4);
return C;
'''

EFFECT_CODE = '''
int Sprite = (int)(Shape.x + 0.001);
float Seed = frac(Shape.x), Add = Shape.y, R = length(At), A = 0.0;
float3 C = float3(RedGreen, BlueCover.x);
if (Sprite == 0) // smoke
{
	float2 W = Texture2DSampleLevel(Noise, NoiseSampler, At * 0.10 + Seed * 3.3, 0.0).rg - 0.5;
	float N = Texture2DSampleLevel(Noise, NoiseSampler, At * 0.16 + Seed * 9.7 + W * 0.12, 0.0).r * 0.56 + Texture2DSampleLevel(Noise, NoiseSampler, At * 0.42 + Seed * 5.1 + W * 0.20, 0.0).g * 0.34 + Texture2DSampleLevel(Noise, NoiseSampler, At * 1.10 + Seed * 2.7 + W * 0.30, 0.0).r * 0.20;
	A = smoothstep(1.0, 0.36, R + (N - 0.55) * 1.35 + 0.20 * (1.0 - saturate(BlueCover.y))) * (1.0 - smoothstep(0.86, 1.0, R)); // thinning smoke breaks up from its edge
	// Fire is brightest in its folds and reddens where it cools.
	float Burn = pow(clamp(N * 1.65, 0.0, 1.7), 2.6);
	float3 Fire = Burn * max(C.r, max(C.g, C.b)) * lerp(lerp(float3(1.0, 0.11, 0.010), float3(1.0, 0.50, 0.15), saturate(Burn * 0.60)), float3(1.0, 0.80, 0.48), saturate(Burn * 0.55 - 0.65));
	// Smoke is round: the side towards the sun is lit.
	float2 E = float2(dot(ddx(At), At), dot(ddy(At), At));
	E = E / max(length(E), 1.0e-6) * min(R, 0.95);
	float3 Bulge = ddx(World) / max(length(ddx(World)), 1.0e-6) * E.x + ddy(World) / max(length(ddy(World)), 1.0e-6) * E.y + normalize(Eye - World) * sqrt(max(1.0 - dot(E, E), 0.0));
	C *= (0.75 + 0.5 * N) * (0.45 + 0.95 * (dot(Bulge, SunDir) * 0.5 + 0.5) * (0.6 + 0.8 * N));
	C = lerp(C, Fire, smoothstep(0.1, 0.5, Add));
}
else if (Sprite == 1) // glowing dot
{
	A = exp(-R * R * 5.0) * (1.0 - smoothstep(0.75, 1.0, R));
}
else if (Sprite == 2) // ring
{
	float D = (R - 0.84) * 13.0;
	A = exp(-D * D);
}
else if (Sprite == 3) // ribbon
{
	A = 1.0 - At.y * At.y;
	A *= A;
}
else if (Sprite == 4) // streak
{
	A = 1.0 - At.y * At.y;
	A *= A * smoothstep(-1.0, 0.6, At.x) * (1.0 - smoothstep(0.9, 1.0, At.x));
}
else if (Sprite == 5) // cloud
{
	float N = Texture2DSampleLevel(Noise, NoiseSampler, At * float2(0.17, 0.12) + Seed * 7.3, 0.0).g * 0.62 + Texture2DSampleLevel(Noise, NoiseSampler, At * float2(0.43, 0.33) + Seed * 3.9, 0.0).r * 0.42;
	A = smoothstep(0.98, 0.32, R + (N - 0.55) * 1.25) * (1.0 - smoothstep(0.82, 1.0, R));
	A = A * A * (3.0 - 2.0 * A);
	C *= 0.80 + 0.30 * clamp(At.y + (N - 0.5) * 1.6, -1.0, 1.0);
}
else // beam of light
{
	float U = At.x * 0.5 + 0.5, Width = lerp(0.05, 1.0, U);
	A = pow(max(1.0 - abs(At.y) / Width, 0.0), 1.5) * pow(max(1.0 - U, 0.0), 1.4);
}
float Soft = Sprite == 5 ? 220.0 : (Sprite == 0 ? 5.0 : 0.2);
A *= clamp((Behind - Here) * 0.01 / Soft, 0.0, 1.0) * clamp((Here * 0.01 - 0.6) / 1.5, 0.0, 1.0) * BlueCover.y;
if (Sprite != 5) // the core has already put clouds into the haze
{
	float F = 1.0 - exp(-length(World - Eye) * 0.01 / Haze);
	C = lerp(C, Fog * (1.0 - Add), F * (1.0 - 0.6 * Add));
}
OutOpacity = saturate(A * (1.0 - Add));
return C * A;
'''

# Where clouds stand, and how thick they are there. The same rules as in the browser preview.
BILLOW_MAP = '''
struct FSgWeather
{
	float Map(Texture2D Tex, SamplerState TexSampler, float2 W, float Cover, float T)
	{
		W += float2(9.0, 4.0) * T;
		float N = Texture2DSampleLevel(Tex, TexSampler, W / 23000.0, 0.0).g * 0.58 + Texture2DSampleLevel(Tex, TexSampler, W.yx / 7900.0 + 0.37, 0.0).r * 0.42, Edge = lerp(0.80, 0.18, Cover);
		return smoothstep(Edge, Edge + 0.20, N);
	}
};
FSgWeather Weather;
float3 P = World * 0.01;
float Stand = Weather.Map(Noise, NoiseSampler, P.xy, Cover, Seconds);
'''
BILLOW_SKIP_CODE = BILLOW_MAP + '''
return float4(Stand, 0.0, 0.0, 0.0);
'''
BILLOW_CODE = BILLOW_MAP + '''
float H = (P.z - CloudBase) / max(CloudTop - CloudBase, 1.0);
OutExtinction = 0.0;
OutGlow = 0.0;
// The map says how much cloud may stand here; the billows decide where it does. Thin clouds stay low.
float Tall = lerp(0.35, 1.0, Stand * Stand), Room = Stand * smoothstep(0.0, 0.07, H) * (1.0 - smoothstep(Tall * 0.35, Tall, H));
if (H > 0.0 && H < 1.0 && Room > 0.02)
{
	float3 Q = P + float3(9.0, 4.0, -1.5) * Seconds;
	float4 N = Texture3DSampleLevel(Shape3, Shape3Sampler, Q / float3(3100.0, 3100.0, 2300.0), 0.0);
	float Billow = saturate((N.r - 0.44) * 2.1), D = saturate((Billow - 1.0 + Room) / (0.35 + 0.65 * Room) * 1.7);
	if (D > 0.0)
	{
		float4 E = Texture3DSampleLevel(Shape3, Shape3Sampler, Q / 640.0 + 0.3, 0.0), Small = Texture3DSampleLevel(Shape3, Shape3Sampler, Q / 170.0 + 0.7, 0.0);
		D = saturate(D - (1.0 - D) * ((E.g * 0.45 + E.b * 0.32 + E.a * 0.23) * 0.50 + (Small.g * 0.6 + Small.b * 0.4) * 0.14));
	}
	OutExtinction = D * 0.030;
	// Light of the sky from above and of the land from below. The engine adds the sun.
	float3 Low = lerp(Beneath, Above, 0.45);
	OutGlow = OutExtinction * lerp(Low, Above, H) * lerp(0.42, 0.18, D);
}
return 0.98;
'''

# Clouds from the OpenClouds plugin (Plugins/OpenClouds, MIT license): its shapes and its scattering, in this game's light.
# The defaults of the parameters that SgDirector.cpp sets, by the names they have in its shaders.
OPEN_CLOUDS = {'OcOrigin': (0.0, 0.0, 0.0, 0.0), 'OcDeck': (2.4, 1.0, 22.0, 0.4), 'OcOptics': (1.4, 0.97, 0.0, 0.0), 'OcDrift': (0.0, 0.0, 0.0, 0.0), 'OcFlow': (0.0, 0.0, 0.0, 0.0),
	'OcForm': (0.0, 0.0, 0.7, 0.0), 'OcCell': (0.0, 0.0, 0.22, 0.0), 'OcWind': (1.0, 0.0, 0.0, 0.0), 'OcPrecip': (0.0, 0.0, 0.0, 0.0), 'OcMedium': (0.0, 1.0, 0.0, 0.0)}
OPEN_CLOUDS_INPUTS = [(name[2:].replace('Form', 'Shape'), name) for name in OPEN_CLOUDS]
OPEN_CLOUDS_CODE = '''
struct FOpenClouds
{
	float3 Water(float HeightCm, float3 WorldCm, float4 Origin, float4 Deck, float4 Optics, float4 Drift, float4 Flow, float4 Shape, float4 Cell, float4 Wind, float4 Precip, float4 Medium,
		Texture2D Field, SamplerState FieldSampler, Texture3D VolumeTex, SamplerState VolumeTexSampler)
	{
/*VOLUME*/
	}
	float3 Albedo(FMaterialPixelParameters Parameters, float3 SampleData, float4 Phase, float4 Repeat)
	{
/*ALBEDO*/
	}
};
FOpenClouds Clouds;
float3 SampleData = Clouds.Water(HeightCm, World, Origin, Deck, Optics, Drift, Flow, Shape, Cell, Wind, Precip, Medium, Field, FieldSampler, VolumeTex, VolumeTexSampler);
OutExtinction = SampleData.x;
// Light of the sky from above and of the land from below. The engine adds the sun.
float H = saturate((HeightCm * 1.0e-5 - Deck.x) / Deck.y), Thick = saturate(SampleData.x / max(Optics.x * 0.0061, 1.0e-5));
OutGlow = SampleData.x * lerp(lerp(Beneath, Above, 0.45), Above, H) * lerp(0.42, 0.18, Thick);
// Under a closed deck more light comes through where it is thin. The rain below it is as dark as its shade.
float2 Place = World.xy * 1.0e-5 / Deck.z - Drift.xy;
float Heavy = Texture2DSampleLevel(Field, FieldSampler, Place * 3.0, 0.0).r * 0.6 + Texture2DSampleLevel(Field, FieldSampler, Place * 11.0 + 0.3, 0.0).g * 0.4;
float Closed = smoothstep(0.55, 0.95, Deck.w) * (1.0 - H);
OutGlow *= lerp(1.0, lerp(1.9, 0.30, smoothstep(0.32, 0.62, Heavy)), Closed) * (HeightCm * 1.0e-5 < Deck.x ? 0.45 : 1.0);
return Clouds.Albedo(Parameters, SampleData, float4(0.90, 0.63, 0.97, 1.0), float4(1.80, 0.20, 0.60, 0.80));
'''


def open_clouds(name):
	"""A shader of the plugin with the files it names put in, or nothing without the plugin."""
	path = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Plugins', 'OpenClouds', 'Shading', name + '.hlsl')
	if not os.path.isfile(path):
		return None
	with open(path, encoding='utf-8') as f:
		return re.sub(r'// @([A-Za-z]\w*)', lambda found: open_clouds(found.group(1)), f.read())


FLAME_CODE = '''
// A volume of burning gas, walked through from front to back inside a cylinder that is 16 nozzle radii long.
// Lengths are in nozzle radii: x down the stream, yz across it. Glow: how hard it burns; Flash 1: a rocket.
float Burn = smoothstep(0.58, 1.22, Glow), Rocket = step(0.5, Flash);
float3 E = LocalEye * 0.01, D = Local * 0.01 - E;
E.x *= -16.0; D.x *= -16.0;
float A = dot(D.yz, D.yz), B = dot(E.yz, D.yz), H = B * B - A * (dot(E.yz, E.yz) - 1.5);
OutOpacity = 0.0;
if (H <= 0.0 || A < 1.0e-9) return 0.0;
H = sqrt(H);
float X0 = (-1.6 - E.x) / D.x, X1 = (15.9 - E.x) / D.x;
float From = max(max((-B - H) / A, min(X0, X1)), 0.0), To = min(min((-B + H) / A, max(X0, X1)), Behind / max(Here, 1.0)); // up to the first solid thing
if (To <= From) return 0.0;
const int N = 28;
float Dt = (To - From) / N, T = From + Dt * frac(52.9829189 * frac(dot(Parameters.SvPosition.xy, float2(0.06711056, 0.00583715))) + frac(Seconds * 7.0)), Run = Dt * length(D);
float3 Sum = 0.0;
for (int I = 0; I < N; ++I, T += Dt)
{
	float3 Q = E + D * T;
	float S = Q.x, R = length(Q.yz), W = atan2(Q.z, Q.y) / 6.28318;
	float N0 = Texture2DSampleLevel(Noise, NoiseSampler, float2(S * 0.055 - Seconds * 2.3, W * 2.0 + S * 0.02), 0.0).r, N1 = Texture2DSampleLevel(Noise, NoiseSampler, float2(S * 0.16 - Seconds * 4.1, W * 3.0), 0.0).g;
	float Gas = 0.6 * N0 + 0.4 * N1, Reach = lerp(lerp(2.4, 11.5, Burn), 13.0, Rocket) * (0.86 + 0.28 * Gas), U = saturate(S / Reach), Free = smoothstep(-0.25, 0.1, S);
	float Edge = 0.86 * (1.0 - 0.80 * pow(max(U, 1.0e-5), 1.25)) + (Gas - 0.5) * 0.26 * smoothstep(0.05, 0.7, U);
	float Fade = pow(max(1.0 - U, 1.0e-5), 1.1) * Burn, Body = (1.0 - smoothstep(Edge * 0.30, Edge, R)) * Fade, Off = (R - Edge * 0.90) / (0.10 + 0.16 * U), Rind = exp(-Off * Off) * Fade;
	float Torn = lerp(1.0, smoothstep(0.22, 0.75, Gas) * 1.8, smoothstep(0.05, 0.6, U));
	float3 C = Body * lerp(float3(0.14, 0.20, 0.80), float3(1.0, 0.34, 0.09), smoothstep(0.02, 0.42, U)) * 0.20 * Torn;
	C += Rind * lerp(float3(0.50, 0.20, 0.34), float3(1.0, 0.33, 0.07), smoothstep(0.0, 0.20, U)) * 0.42 * Torn;
	C += (1.0 - smoothstep(0.0, Edge * 0.62, R)) * pow(max(1.0 - U, 1.0e-5), 2.6) * Burn * float3(1.0, 0.58, 0.28) * 0.75; // one smooth, hot core
	C = lerp(C, (Body * float3(1.0, 0.62, 0.30) * 1.4 + Rind * float3(1.0, 0.40, 0.12)) * Torn, Rocket);
	C *= Free;
	C += (1.0 - Free) * (1.0 - smoothstep(0.75, 0.95, R)) * (0.10 + 0.9 * smoothstep(0.3, 0.8, R)) * float3(1.0, 0.36, 0.10) * (0.05 + 0.75 * Burn) * (0.6 + 0.8 * N1); // fire inside the pipe
	Sum += C * Run;
}
float Top = max(max(Sum.r, Sum.g), Sum.b) + 1.0e-4;
float Seen = 1.0 - exp(-Top * 0.8);
OutOpacity = Seen * 0.92; // dense fire hides what is behind it, or it would drown in daylight
return pow(Sum / Top, 1.45) * Seen * (1.2 + 2.6 * max(Burn, Rocket)) * (0.6 + 0.9 * Seen) * 1.6;
'''

# Hot air bends the light: how far the picture behind is shifted. At: along the plume and across it.
HEAT_CODE = '''
float R = length(At), Seed = frac(Shape.x) * 7.0, Far = max(Here * 0.01, 1.0);
float2 Q = At * 0.17 + float2(-Seconds * 0.55, Seed), Fine = At * 0.45 + float2(-Seconds * 1.10, Seed * 1.7);
float2 Wave = (Texture2DSampleLevel(Noise, NoiseSampler, Q, 0.0).rg - 0.5) + 0.6 * (Texture2DSampleLevel(Noise, NoiseSampler, Fine, 0.0).gr - 0.5);
float Fade = (1.0 - smoothstep(0.35, 1.0, R)) * saturate((Behind - Here) * 0.01 / 2.0) * saturate((Far - 2.0) / 4.0) * BlueCover.y;
float2 Shift = clamp(Wave * RedGreen.x * 14.0 / Far, -0.02, 0.02) * Fade;
OutOpacity = 0.0;
OutBend = float3(Shift, 0.0);
return 0.0;
'''


# ---- Building ---------------------------------------------------------------------------------------

class Builder:
	"""One material: fetches each input once, then wires Custom nodes to the outputs."""

	def __init__(self, name, textures, **settings):
		path = '{}/{}'.format(FOLDER, name)
		assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
		if assets.does_asset_exist(path):
			self.material = assets.load_asset(path)
			unreal.MaterialEditingLibrary.delete_all_material_expressions(self.material)
		else:
			tools = unreal.AssetToolsHelpers.get_asset_tools()
			self.material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
		if not self.material:
			raise RuntimeError('could not create ' + path)
		for key, value in settings.items():
			self.material.set_editor_property(key, value)
		self.name = name
		self.textures = textures
		self.fetched = {}

	def node(self, kind, column, **properties):
		node = unreal.MaterialEditingLibrary.create_material_expression(self.material, kind, column * 320 - 1280, len(self.fetched) * 110)
		if not node:
			raise RuntimeError('{}: could not add {}'.format(self.name, kind))
		for key, value in properties.items():
			# Every announced change recompiles the unfinished material. Only new outputs have to be announced.
			quiet = key != 'additional_outputs'
			node.set_editor_property(key, value, unreal.PropertyAccessChangeNotifyMode.NEVER if quiet else unreal.PropertyAccessChangeNotifyMode.DEFAULT)
		return node

	def wire(self, source, target, pin=''):
		node, output = source
		if not unreal.MaterialEditingLibrary.connect_material_expressions(node, output, target, pin):
			raise RuntimeError('{}: could not connect {}'.format(self.name, pin or output or 'nodes'))

	def fetch(self, name):
		"""The node output that feeds a shader input, made on first use."""
		if name not in self.fetched:
			self.fetched[name] = self.make(name)
		return self.fetched[name]

	def make(self, name):
		scalar = {'Glow': 1.0, 'Flash': 0.0, 'Night': 0.0, 'Storm': 0.0, 'Lightning': 0.0, 'SunPower': 1.0, 'Clear': 1.0, 'Outdoors': 1.0, 'Swell': 520.0, 'Below': 0.0, 'Cover': 1.0, 'CloudBase': 2400.0, 'CloudTop': 3400.0, 'Haze': 30000.0, 'Shore': -1000000.0}
		vector = {'Above': (0.3, 0.4, 0.6), 'Beneath': (0.1, 0.1, 0.1), 'SunDir': (0.5, 0.3, 0.8), 'Sun': (1.0, 0.9, 0.75), 'Zenith': (0.1, 0.25, 0.5), 'Horizon': (0.6, 0.7, 0.8), 'Fog': (0.6, 0.65, 0.7), 'Water': (0.02, 0.09, 0.11), 'Daylight': (0.1, 0.1, 0.1), 'ReliefBox': (1.0e9, 1.0e9, 1.0, 1.0)}
		for k in range(8):
			vector['Contact%d' % k] = (0.0, 0.0, 0.0)
		for k in range(4):
			vector['Gauge%d' % k] = (0.0, 0.0, 0.0)
			vector['LayerA%d' % k] = (0.5, 0.42, 0.3, 0.9)  # with the roughness
			vector['LayerB%d' % k] = (0.4, 0.34, 0.25, 0.0)  # with the style
		uv = {'Coat': 0, 'Kind': 1, 'At': 0, 'RedGreen': 1, 'BlueCover': 2, 'Shape': 3}
		if name in scalar:
			return self.node(unreal.MaterialExpressionScalarParameter, 0, parameter_name=name, default_value=scalar[name]), ''
		if name in vector:
			return self.node(unreal.MaterialExpressionVectorParameter, 0, parameter_name=name, default_value=unreal.LinearColor(*(vector[name] + (0.0,))[:4])), ''
		if name.endswith('W') and name[:-1] in vector:  # the fourth number
			return self.fetch(name[:-1])[0], 'A'
		if name == 'Altitude':  # above the sea, for a volume
			return self.node(unreal.MaterialExpressionCloudSampleAttribute, 0), 'Altitude'
		if name in OPEN_CLOUDS:  # all four numbers of a vector
			node = self.node(unreal.MaterialExpressionVectorParameter, 0, parameter_name=name, default_value=unreal.LinearColor(*OPEN_CLOUDS[name]))
			whole = self.node(unreal.MaterialExpressionAppendVector, 1)
			self.wire((node, ''), whole, 'A')
			self.wire((node, 'A'), whole, 'B')
			return whole, ''
		if name in uv:
			return self.node(unreal.MaterialExpressionTextureCoordinate, 0, coordinate_index=uv[name]), ''
		if name in self.textures:
			return self.node(unreal.MaterialExpressionTextureObjectParameter, 0, parameter_name=name, texture=self.textures[name], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), ''
		if name == 'Paint':
			return self.node(unreal.MaterialExpressionVertexColor, 0), ''
		if name == 'Coverage':
			return self.fetch('Paint')[0], 'A'
		if name == 'WorldNormal':
			return self.node(unreal.MaterialExpressionVertexNormalWS, 0), ''
		if name == 'ToEye':
			return self.node(unreal.MaterialExpressionCameraVectorWS, 0), ''
		if name == 'Seconds':
			return self.node(unreal.MaterialExpressionTime, 0), ''
		if name == 'Behind':
			return self.node(unreal.MaterialExpressionSceneDepth, 0), ''
		if name == 'Here':
			return self.node(unreal.MaterialExpressionPixelDepth, 0), ''
		if name == 'Position':
			return self.node(unreal.MaterialExpressionWorldPosition, 0), ''
		if name == 'FlatPosition':  # before the vertex shader moves it
			return self.node(unreal.MaterialExpressionWorldPosition, 0, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS), ''
		if name == 'CameraPosition':
			return self.node(unreal.MaterialExpressionCameraPositionWS, 0), ''
		if name in ('World', 'FlatWorld', 'Eye'):  # large coordinates, cut down to plain floats
			node = self.node(unreal.MaterialExpressionTruncateLWC, 1)
			self.wire(self.fetch({'World': 'Position', 'FlatWorld': 'FlatPosition', 'Eye': 'CameraPosition'}[name]), node)
			return node, ''
		if name == 'Local':
			node = self.node(unreal.MaterialExpressionTransformPosition, 1, transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD, transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
			self.wire(self.fetch('Position'), node)
			return node, ''
		if name == 'LocalEye':  # the camera, as the model sees it
			node = self.node(unreal.MaterialExpressionTransformPosition, 1, transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD, transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
			self.wire(self.fetch('CameraPosition'), node)
			return node, ''
		if name == 'LocalNormal':
			node = self.node(unreal.MaterialExpressionTransform, 1, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
			self.wire(self.fetch('WorldNormal'), node)
			return node, ''
		raise KeyError(name)

	def code(self, description, text, inputs, main, others=()):
		"""A Custom node. inputs: names used by the code, or (name in the code, name to fetch).
		main and others: (material property, output type), the latter with the name used by the code in front."""
		pairs = [(i, i) if isinstance(i, str) else i for i in inputs]
		pins = []
		for pin, _ in pairs:
			item = unreal.CustomInput()
			item.set_editor_property('input_name', pin)
			pins.append(item)
		outputs = []
		for name, _, kind in others:
			item = unreal.CustomOutput()
			item.set_editor_property('output_name', name)
			item.set_editor_property('output_type', kind)
			outputs.append(item)
		node = self.node(unreal.MaterialExpressionCustom, 3, description=description, code=text.strip() + '\n', output_type=main[1], inputs=pins, additional_outputs=outputs)
		for pin, source in pairs:
			self.wire(self.fetch(source), node, pin)
		for output, target in [('', main[0])] + [(name, target) for name, target, _ in others]:  # no name: the first
			if not unreal.MaterialEditingLibrary.connect_material_property(node, output, target):
				raise RuntimeError('{}: could not connect output {}'.format(self.name, output or 'number one'))

	def loose(self, description, text, inputs, kind, target, pin):
		"""A Custom node that feeds a pin of another node."""
		pairs = [(i, i) if isinstance(i, str) else i for i in inputs]
		pins = []
		for name, _ in pairs:
			item = unreal.CustomInput()
			item.set_editor_property('input_name', name)
			pins.append(item)
		node = self.node(unreal.MaterialExpressionCustom, 3, description=description, code=text.strip() + '\n', output_type=kind, inputs=pins)
		for name, source in pairs:
			self.wire(self.fetch(source), node, name)
		self.wire((node, ''), target, pin)

	def finish(self, stamp):
		assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
		unreal.MaterialEditingLibrary.recompile_material(self.material)
		assets.set_metadata_tag(self.material, STAMP, stamp)
		if not assets.save_loaded_asset(self.material, False):
			raise RuntimeError('could not save ' + self.name)


def import_picture(name, folder='', packed=False):
	"""Art/<folder><name>.png as the texture T_Sg<name>. packed: compressed, for the large photographs."""
	source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Art', folder + name + '.png')
	if not os.path.isfile(source):
		raise RuntimeError('missing ' + source)
	task = unreal.AssetImportTask()
	for key, value in dict(filename=source, destination_path=FOLDER, destination_name='T_Sg' + name, automated=True, replace_existing=True, save=False).items():
		task.set_editor_property(key, value)
	unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
	assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
	texture = assets.load_asset(FOLDER + '/T_Sg' + name)
	if not texture:
		raise RuntimeError('could not import ' + source)
	texture.set_editor_property('srgb', False)  # plain numbers, not colours
	texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_BC7 if packed else unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
	assets.save_loaded_asset(texture, False)
	return texture



def stamp():
	"""Changes whenever this file does."""
	with open(os.path.abspath(__file__), 'rb') as f:
		return hashlib.sha1(f.read().replace(b'\r\n', b'\n')).hexdigest()[:12]


def build():
	mark = stamp()
	one, three = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
	to = unreal.MaterialProperty
	unlit, lit = unreal.MaterialShadingModel.MSM_UNLIT, unreal.MaterialShadingModel.MSM_DEFAULT_LIT
	with unreal.ScopedSlowTask(12, 'Building the materials of SALTGLASS') as work:
		work.make_dialog()

		work.enter_progress_frame(1)
		noise, patterns = import_picture('Noise'), import_picture('Ground')
		plain = {'Noise': noise}
		photo = {name: import_picture(name, 'Photo/', True) for name in ('Tarmac', 'Concrete', 'Steel', 'Rock', 'Sand')}
		solid = dict(plain, Tarmac=photo['Tarmac'], Concrete=photo['Concrete'], Steel=photo['Steel'])
		# The game puts its own pictures in place of the last two (SgDirector.cpp).
		sky, ground = dict(plain, SkyMap=noise), dict(plain, Patterns=patterns, Relief=noise, SandPhoto=photo['Sand'], RockPhoto=photo['Rock'])

		work.enter_progress_frame(1)
		surface = ['World', 'Eye', 'WorldNormal', 'Local', 'LocalEye', 'LocalNormal', 'Paint', 'Coat', 'Kind', 'Glow', 'Flash', 'Night', 'Daylight', 'Noise', 'Tarmac', 'Concrete', 'Steel']
		gauges = ['Seconds'] + ['%s%d%s' % (name, k, w) for name, count in (('Gauge', 4), ('Contact', 8)) for k in range(count) for w in ('', 'W')]
		dark = '/*SCREEN*/Shine = float3(0.02, 0.10, 0.09);\n'
		if dark not in SURFACE_CODE:
			raise RuntimeError('the place of the displays is missing in SURFACE_CODE')
		for name, text, inputs in (('M_SgSurface', SURFACE_CODE.replace('/*SCREEN*/', ''), surface), ('M_SgCockpit', DISPLAY_CODE + SURFACE_CODE.replace(dark, SCREEN_CODE), surface + gauges)):
			m = Builder(name, solid, shading_model=lit, tangent_space_normal=False, used_with_nanite=True)
			m.code('Metal and walls', text, inputs,
				(to.MP_BASE_COLOR, three), [('OutMetal', to.MP_METALLIC, one), ('OutRough', to.MP_ROUGHNESS, one), ('OutShine', to.MP_EMISSIVE_COLOR, three), ('OutNormal', to.MP_NORMAL, three)])
			m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgGlass', plain, shading_model=lit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
		m.code('Canopy', GLASS_CODE, ['WorldNormal', 'ToEye', 'Paint'],
			(to.MP_BASE_COLOR, three), [('OutRough', to.MP_ROUGHNESS, one), ('OutOpacity', to.MP_OPACITY, one)])
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgGround', ground, shading_model=lit, tangent_space_normal=False)
		m.code('Ground', GROUND_CODE, ['World', 'Eye', 'WorldNormal', ('Weights', 'Paint'), ('Weight3', 'Coverage'), 'ReliefBox', 'ReliefBoxW', 'Shore', 'Patterns', 'Relief', 'Noise', 'SandPhoto', 'RockPhoto'] + ['Layer%s%d%s' % (s, k, w) for s in 'AB' for k in range(4) for w in ('', 'W')],
			(to.MP_BASE_COLOR, three), [('OutMetal', to.MP_METALLIC, one), ('OutRough', to.MP_ROUGHNESS, one), ('OutNormal', to.MP_NORMAL, three)])
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgWater', plain, shading_model=lit, tangent_space_normal=False)
		m.code('Sea', WATER_CODE, ['World', 'Eye', 'Seconds', 'Storm', 'SunPower', 'Water', 'Noise'],
			(to.MP_BASE_COLOR, three), [('OutShine', to.MP_EMISSIVE_COLOR, three), ('OutRough', to.MP_ROUGHNESS, one), ('OutNormal', to.MP_NORMAL, three)])
		quarter = m.node(unreal.MaterialExpressionConstant, 3, r=0.25)  # water reflects 2 %, half of what plastic does
		if not unreal.MaterialEditingLibrary.connect_material_property(quarter, '', to.MP_SPECULAR):
			raise RuntimeError('M_SgWater: could not connect the specular level')
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgSky', sky, shading_model=unlit, two_sided=True, is_sky=True)
		m.code('Sky', SKY_DOME_CODE, ['SunDir', 'Sun', 'Horizon', 'Fog', 'SunPower', 'Storm', 'Lightning', 'SkyMap', 'ToEye', 'Seconds', 'Night', 'Clear', 'Outdoors', 'Noise'], (to.MP_EMISSIVE_COLOR, three))
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgClouds', plain, shading_model=unlit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, compute_fog_per_pixel=True)
		m.code('Cloud deck', CLOUD_CODE, ['World', 'Eye', 'Seconds', 'SunDir', 'Sun', 'Zenith', 'Horizon', 'SunPower', 'Lightning', 'Below', 'Swell', 'Cover', 'Behind', 'Here', 'Noise'],
			(to.MP_EMISSIVE_COLOR, three), [('OutOpacity', to.MP_OPACITY, one)])
		m.code('Waves of the deck', CLOUD_LIFT_CODE, [('World', 'FlatWorld'), 'Seconds', 'Swell', 'Noise'], (to.MP_WORLD_POSITION_OFFSET, three))
		m.finish(mark)

		work.enter_progress_frame(1)
		shape = unreal.load_asset('/Engine/EngineSky/VolumetricClouds/T_VolumeNoiseShape64')  # the game puts its own in its place
		m = Builder('M_SgBillows', dict(plain, Shape3=shape), blend_mode=unreal.BlendMode.BLEND_ADDITIVE, material_domain=unreal.MaterialDomain.MD_VOLUME, used_with_volumetric_cloud=True)
		m.code('Clouds', BILLOW_CODE, ['World', 'Seconds', 'Cover', 'CloudBase', 'CloudTop', 'Above', 'Beneath', 'Noise', 'Shape3'],
			(to.MP_BASE_COLOR, three), [('OutExtinction', to.MP_SUBSURFACE_COLOR, three), ('OutGlow', to.MP_EMISSIVE_COLOR, three)])
		lobes = m.node(unreal.MaterialExpressionVolumetricAdvancedMaterialOutput, 4, const_phase_g=0.78, const_phase_g2=-0.25, const_phase_blend=0.45,
			multi_scattering_approximation_octave_count=1, const_multi_scattering_contribution=0.55, const_multi_scattering_occlusion=0.28, const_multi_scattering_eccentricity=0.4)
		m.loose('Empty sky', BILLOW_SKIP_CODE, ['World', 'Seconds', 'Cover', 'Noise'], unreal.CustomMaterialOutputType.CMOT_FLOAT4, lobes, 'ConservativeDensity')
		m.finish(mark)

		work.enter_progress_frame(1)
		field, vapour = (unreal.load_asset(path) if open_clouds('Volume') else None for path in ('/OpenClouds/Sky/T_Weather', '/OpenClouds/Native/T_Vapour'))
		if field and vapour:
			m = Builder('M_SgOpenClouds', dict(plain, Field=field, VolumeTex=vapour), blend_mode=unreal.BlendMode.BLEND_ADDITIVE, material_domain=unreal.MaterialDomain.MD_VOLUME, used_with_volumetric_cloud=True,
				float_precision_mode=unreal.MaterialFloatPrecisionMode.MFPM_FULL)
			m.code('Clouds and rain', OPEN_CLOUDS_CODE.replace('/*VOLUME*/', open_clouds('Volume')).replace('/*ALBEDO*/', open_clouds('CloudAlbedo')),
				[('HeightCm', 'Altitude'), 'World', 'Above', 'Beneath', 'Field', 'VolumeTex'] + OPEN_CLOUDS_INPUTS,
				(to.MP_BASE_COLOR, three), [('OutExtinction', to.MP_SUBSURFACE_COLOR, three), ('OutGlow', to.MP_EMISSIVE_COLOR, three)])
			lobes = m.node(unreal.MaterialExpressionVolumetricAdvancedMaterialOutput, 4, const_phase_g=0.90, const_phase_g2=0.63, const_phase_blend=0.97, gray_scale_material=False, ray_march_volume_shadow=True,
				multi_scattering_approximation_octave_count=1, clamp_multi_scattering_contribution=False, const_multi_scattering_occlusion=0.20, const_multi_scattering_eccentricity=0.60)
			m.loose('Empty sky', open_clouds('Conservative'), [('HeightCm', 'Altitude')] + [pair for pair in OPEN_CLOUDS_INPUTS if pair[0] in ('Deck', 'Optics', 'Precip', 'Medium')], three, lobes, 'ConservativeDensity')
			m.loose('Repeated scattering', 'float4 Repeat = float4(1.80, 0.20, 0.60, 0.80);\n' + open_clouds('Repeated'), [('HeightCm', 'Altitude')], one, lobes, 'MultiScatteringContribution')
			m.finish(mark)
		else:
			unreal.log_warning('SALTGLASS: without the OpenClouds plugin the game draws its own clouds.')

		work.enter_progress_frame(1)
		m = Builder('M_SgEffects', plain, shading_model=unlit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_ALPHA_COMPOSITE, use_translucency_vertex_fog=False, enable_responsive_aa=True)
		m.code('Sprites', EFFECT_CODE, ['World', 'Eye', 'At', 'RedGreen', 'BlueCover', 'Shape', 'SunDir', 'Fog', 'Haze', 'Behind', 'Here', 'Noise'],
			(to.MP_EMISSIVE_COLOR, three), [('OutOpacity', to.MP_OPACITY, one)])
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgHeat', plain, shading_model=unlit, two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, use_translucency_vertex_fog=False, enable_responsive_aa=True, refraction_method=unreal.RefractionMode.RM_2D_OFFSET)
		m.code('Hot air', HEAT_CODE, ['At', 'RedGreen', 'BlueCover', 'Shape', 'Seconds', 'Behind', 'Here', 'Noise'],
			(to.MP_EMISSIVE_COLOR, three), [('OutOpacity', to.MP_OPACITY, one), ('OutBend', to.MP_REFRACTION, three)])
		m.finish(mark)

		work.enter_progress_frame(1)
		m = Builder('M_SgFlame', plain, shading_model=unlit, two_sided=False, blend_mode=unreal.BlendMode.BLEND_ALPHA_COMPOSITE, enable_responsive_aa=True)
		m.code('Exhaust', FLAME_CODE, ['Local', 'LocalEye', 'Glow', 'Flash', 'Seconds', 'Behind', 'Here', 'Noise'], (to.MP_EMISSIVE_COLOR, three), [('OutOpacity', to.MP_OPACITY, one)])
		m.finish(mark)
	unreal.log('SALTGLASS: the materials are ready.')


def outdated():
	assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
	mark = stamp()
	for name in ('M_SgSurface', 'M_SgCockpit', 'M_SgGlass', 'M_SgGround', 'M_SgWater', 'M_SgSky', 'M_SgClouds', 'M_SgBillows', 'M_SgEffects', 'M_SgHeat', 'M_SgFlame'):
		path = '{}/{}'.format(FOLDER, name)
		if not assets.does_asset_exist(path) or assets.get_metadata_tag(assets.load_asset(path), STAMP) != mark:
			return True
	return False


if __name__ == '__main__':
	build()
